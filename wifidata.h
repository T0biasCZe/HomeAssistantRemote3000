#ifndef WIFIDATA_H
#define WIFIDATA_H

#include "Arduino.h"

enum WiFiType {
    UNENCRYPTED_WIFI = 0,
    NORMAL_WIFI = 1,
    //WPA2_ENTERPRISE_WIFI = 2,
    //WPA2_ENTERPRISE_CUSTOM_CERT_WIFI = 3
};

struct wifi {
    String ssid;
    WiFiType type;
    String password;
    String identity;
    String username;
    String anonymous_identity;
    bool custom_ip;
    String ip;
    String subnet;
    String gateway;
    String dns1;
    String dns2;
    const static char* certificate;
};
extern uint8_t number_of_wifis;
extern struct wifi wifi_list[];

#endif
