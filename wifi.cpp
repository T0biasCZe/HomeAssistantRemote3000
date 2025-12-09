#include <ESP8266WiFi.h>       // ESP8266 WiFi library
//#include <ESP8266WiFiMulti.h> // Uncomment if needed for multiple networks (if not using custom logic)
#include "wifidata.h"          // Your Wi-Fi data header file

int join_wifi() {
    int n = WiFi.scanNetworks();
    Serial.print("Found ");
    Serial.print(n);
    Serial.println(" networks");

    for (uint8_t i_scan = 0; i_scan < n; i_scan++) {
        Serial.println(WiFi.SSID(i_scan));
        for (uint8_t i_list = 0; i_list < number_of_wifis; i_list++) {
            if (WiFi.SSID(i_scan) == wifi_list[i_list].ssid) {
                Serial.print("\nTrying to connect to ");
                Serial.println(WiFi.SSID(i_scan));

                if (wifi_list[i_list].custom_ip) {
                    IPAddress ip, subnet, gateway, dns1, dns2;
                    ip.fromString(wifi_list[i_list].ip.c_str());
                    subnet.fromString(wifi_list[i_list].subnet.c_str());
                    gateway.fromString(wifi_list[i_list].gateway.c_str());
                    dns1.fromString(wifi_list[i_list].dns1.c_str());
                    dns2.fromString(wifi_list[i_list].dns2.c_str());
                    
                    WiFi.config(ip, gateway, subnet, dns1, dns2);
                    Serial.println("Configured static IP and DNS");
                }

                switch (wifi_list[i_list].type) {
                    case UNENCRYPTED_WIFI:
                        WiFi.begin(wifi_list[i_list].ssid.c_str());
                        break;
                    case NORMAL_WIFI:
                        WiFi.begin(wifi_list[i_list].ssid.c_str(), wifi_list[i_list].password.c_str());
                        break;
                    default:
                        Serial.println("WiFi type not supported on ESP8266.");
                        continue;
                }
                Serial.println("Waiting for connection...");
                
                WiFi.setOutputPower(20.5);
                WiFi.setSleepMode(WIFI_NONE_SLEEP);

                for (uint16_t wait = 0; wait < 512; wait++) {
                    if (WiFi.status() == WL_CONNECTED) {
                        Serial.print("Successfully connected to ");
                        Serial.println(WiFi.SSID());
                        return i_list; // return the index
                    }
                    delay(10);
                }
            }
        }
    }
    Serial.println("Unable to connect to any Wi-Fi");
    return -1;
}

bool rejoin_wifi(uint8_t index) {
    if (index >= number_of_wifis) return false;

    Serial.println("Reconnecting to wifi");

    if (wifi_list[index].custom_ip) {
        IPAddress ip, subnet, gateway, dns1, dns2;
        ip.fromString(wifi_list[index].ip.c_str());
        subnet.fromString(wifi_list[index].subnet.c_str());
        gateway.fromString(wifi_list[index].gateway.c_str());
        dns1.fromString(wifi_list[index].dns1.c_str());
        dns2.fromString(wifi_list[index].dns2.c_str());
        WiFi.config(ip, gateway, subnet, dns1, dns2);
        Serial.println("Configured static IP and DNS");
    }
    

    switch (wifi_list[index].type) {
        case UNENCRYPTED_WIFI:
            WiFi.begin(wifi_list[index].ssid.c_str());
            break;
        case NORMAL_WIFI:
            WiFi.begin(wifi_list[index].ssid.c_str(), wifi_list[index].password.c_str());
            break;
        default:
            Serial.println("WiFi type not supported on ESP8266.");
            return false;
    }

    WiFi.setOutputPower(20.5);
    WiFi.setSleepMode(WIFI_NONE_SLEEP);

    Serial.print("Reconnecting to ");
    Serial.println(wifi_list[index].ssid);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
        delay(100);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("Reconnected to ");
        Serial.println(wifi_list[index].ssid);
        return true;
    } else {
        Serial.println("Reconnection failed");
        return false;
    }
}
