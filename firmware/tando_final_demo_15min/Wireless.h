#pragma once

void setupWireless(const char *version);
void updateWireless();
bool suspendWireless();
bool consumeWirelessCommand(char c);
void reportNetwork();
bool requestNetworkTrial(char *payload);
bool confirmNetworkTrial();
bool trialActive();
bool requestRestart();
