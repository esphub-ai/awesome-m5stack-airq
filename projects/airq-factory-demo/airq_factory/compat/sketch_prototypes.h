// SPDX-License-Identifier: MIT
// The Arduino build declares every function of a sketch before its first function definition;
// this is that list for AirQUserDemo.ino (inserted by CMakeLists.txt before setup()).
#pragma once

void setup();
void loop();
void factoryApp(ButtonEvent_t *buttonEvent);
void mainApp(ButtonEvent_t *buttonEvent);
void ezdataApp(ButtonEvent_t *buttonEvent);
void settingApp(ButtonEvent_t *buttonEvent);
void apSettingApp(ButtonEvent_t *buttonEvent);
void ezdataServiceTask();
void networkStatusUpdateServiceTask();
void shutdownServiceTask(ButtonEvent_t *buttonEvent);
void buttonTask(void *);
void btnAClickEvent();
void btnALongPressStartEvent();
void btnBClickEvent();
void btnBLongPressStartEvent();
void btnPowerClickEvent();
void wifiAPSTASetup();
void wifiStartAP();
void timeavailable(struct timeval *t);
void onWiFiGotIP(WiFiEvent_t event, WiFiEventInfo_t info);
void onWiFiDisconnected(WiFiEvent_t event, WiFiEventInfo_t info);
bool uploadSensorRawData(EzData &ezdataHanlder);
WakeupType_t getDeviceWakeupType();
time_t bm8563ToTime(I2C_BM8563 &bm8563);
void countdownServiceTask();
void shutdown();
void showWiFiSSID();
void factoryReset();
void _ctime(uint32_t seconds, String &text);
void TZConvert(const String &old, String &out);
