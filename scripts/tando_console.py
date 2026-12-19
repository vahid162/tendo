"""Tando TLS-PSK console. Launch via console-windows.ps1 with Python 3.13+."""
import hashlib
import hmac
import socket
import ssl
import sys
import time

SINGLE = set("p12sulweghrbitn?")


def context(secret):
    if not getattr(ssl, "HAS_PSK", False):
        raise RuntimeError("Python with TLS-PSK support is required")
    verifier = hashlib.sha256(secret).hexdigest().encode("ascii")
    key = hmac.digest(verifier, b"tando/debug/tls-psk/v1", "sha256")
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    ctx.minimum_version = ctx.maximum_version = ssl.TLSVersion.TLSv1_2
    # Mutual PSK authentication. There is no certificate fallback.
    ctx.check_hostname = False
    ctx.verify_mode = ssl.CERT_NONE
    ctx.set_ciphers("PSK-AES128-GCM-SHA256")
    ctx.set_psk_client_callback(lambda hint: ("tando-debug", key))
    return ctx


def reply(stream, marker):
    lines = []
    for _ in range(512):
        line = stream.readline(1024)
        if not line:
            raise ConnectionError("Device disconnected before acknowledgement")
        text = line.decode("ascii", "replace").rstrip("\r\n")
        print(text)
        if text == marker:
            return lines
        lines.append(text)
    raise RuntimeError("Reply too long")


def execute(sock, stream, command, payload):
    if command == "watch":
        return
    if command == "wifi":
        line = b"wifi " + payload
    elif command == "reset-progress":
        sock.sendall(b"D\n")
        if "RESET PENDING" not in reply(stream, "TANDO END"):
            raise RuntimeError("Reset not armed")
        line = b"CONFIRM RESET"
    elif command in SINGLE or command in {"history", "cards", "confirm-wifi", "reboot"}:
        line = command.encode("ascii")
    else:
        raise ValueError("Unsupported command")
    if any(c < 32 or c > 126 for c in line):
        raise ValueError("Invalid input")
    sock.sendall(line + b"\n")
    lines = reply(stream, "TANDO END")
    expected = {"wifi": "WIFI TRIAL 120s", "confirm-wifi": "WIFI SAVED",
                "reboot": "RESTART SCHEDULED", "reset-progress": "RESET DONE",
                "cards": "LIVE CARD IDS ON FOR THIS SESSION"}
    if command in expected and expected[command] not in lines:
        raise RuntimeError("Action not accepted")
    if command == "wifi":
        print("Join the new network and run -Command confirm-wifi within 120 seconds.")


def follow(sock, stream, seconds):
    stop = time.monotonic() + seconds if seconds else float("inf")
    ping = time.monotonic() + 20
    # Keep one buffered reader for both acknowledgements and live events.
    sock.settimeout(16)
    while time.monotonic() < stop:
        remaining = stop - time.monotonic()
        if remaining <= 0:
            return
        sock.settimeout(min(remaining, 16))
        try:
            line = stream.readline(1024)
        except TimeoutError:
            # On Windows the socket timer may fire just before the deadline.
            if remaining <= 16:
                return
            raise
        if not line:
            raise ConnectionError("Device disconnected")
        print(time.strftime("[%H:%M:%S]"), line.decode("ascii", "replace").rstrip())
        if time.monotonic() >= ping:
            sock.sendall(b"ping\n")
            ping = time.monotonic() + 20


def main():
    address, command, value = sys.argv[1:]
    seconds = int(value)
    ctx = context(sys.stdin.buffer.readline().strip())
    payload = sys.stdin.buffer.readline().strip()
    with socket.create_connection((address, 3233), timeout=7) as tcp:
        with ctx.wrap_socket(tcp, suppress_ragged_eofs=False) as sock:
            print("Authenticated", sock.version(), sock.cipher()[0])
            with sock.makefile("rb") as stream:
                reply(stream, "TANDO READY")
                execute(sock, stream, command, payload)
                if (seconds or command in {"watch", "cards"}) and command not in {"wifi", "reboot"}:
                    follow(sock, stream, seconds)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
    except (OSError, ValueError, RuntimeError) as error:
        print("Console error:", error, file=sys.stderr)
        sys.exit(1)
