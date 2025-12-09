#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WebSocketsClient.h>
#include <stdint.h>

#include "Arduino.h"
#include "wifi.h"

extern String haToken;
extern String haIp;
extern const uint16_t haPort;

// ===== PINOUT =====
// LEDs
#define LED1   D2
#define LED2   D1
#define LED3   D5

// Buttons
#define BTN1   D4
#define BTN2   D3
#define BTN3   RX
#define BTN4   D8 //D8 ma na sobě pulldown!!!

// Rotary Encoder
#define ENC_CLK  D6
#define ENC_DT   D7

#define TIMEOUT_SELECT 10000 //LEDka vyberu přestane blikat po tomhle času


bool deviceStates[3] = {false, false, false};

uint8_t selectedDevice = 0; //0-2
uint32_t casZmenySelectu = 0;


// ROTAČNÍ ENKÓDER

volatile int lastCLK = HIGH;
void RotatedLeft() {
		Serial.println("Rotated Left");
		sendRotate(selectedDevice, -1);

		if(selectedDevice > 2) return;
		casZmenySelectu = millis(); //prodloužit čas výběru při interakci
}

void RotatedRight() {
		Serial.println("Rotated Right");
		sendRotate(selectedDevice, +1);
		if(selectedDevice > 2) return;
		casZmenySelectu = millis(); //prodloužit čas výběru při interakci
}

ICACHE_RAM_ATTR void handleEncoder() {
	int clkState = digitalRead(ENC_CLK);
	int dtState  = digitalRead(ENC_DT);

	// detect only when CLK changes LOW → HIGH
	if (clkState == HIGH && lastCLK == LOW) {
		if (dtState == LOW) {
			RotatedRight();
		} else {
			RotatedLeft();
		}
	}

	lastCLK = clkState;
}



//ČUDLÍKY

const uint8_t buttonPins[4] = { BTN1, BTN2, BTN3, BTN4 };
const uint8_t buttonPressedState[4] = {LOW, LOW, LOW, HIGH}; //btn4 je aktivni při high protože ma pull down bo boot gpio 15

bool buttonState[4]       = { HIGH, HIGH, HIGH, HIGH };   // aktuální stav
bool lastButtonState[4]   = { HIGH, HIGH, HIGH, HIGH };   // stav minule
unsigned long lastDebounceTime[4] = {0,0,0,0};

const unsigned long debounceDelay = 30; // ms


void OnButtonPressed(uint8_t index) {
		Serial.printf("Zmacknuto tlacitko %d\n", index + 1);
		if(index < 3) {
			SetLEDSelected(selectedDevice, false);
			selectedDevice = index;
			SetLEDSelected(selectedDevice, true);
			casZmenySelectu = millis();
		} else {
			// Tlačítko 4 - přepnout stav vybraného zařízení
			if(selectedDevice > 2) return; 

			casZmenySelectu = millis(); //prodloužit čas výběru při interakci

			bool currentState = deviceStates[selectedDevice];
			currentState = !currentState;
			deviceStates[selectedDevice] = currentState;

			sendToggle(selectedDevice, deviceStates[selectedDevice]);

			SetLEDOn(selectedDevice, currentState);
		}
}



void UpdateButtons() {
	for (uint8_t i = 0; i < 4; i++) {

		int reading = digitalRead(buttonPins[i]);

		if (reading != lastButtonState[i]) {
			lastDebounceTime[i] = millis();
		}

		if ((millis() - lastDebounceTime[i]) > debounceDelay) {
			if (reading != buttonState[i]) {
				buttonState[i] = reading;

				if (buttonState[i] == buttonPressedState[i]) {
					OnButtonPressed(i);
				}
			}
		}

		lastButtonState[i] = reading;
	}
}

// LED

typedef struct {
	bool deviceOn;
	bool selected;
} LedState;

LedState ledStates[3] = {0};

uint32_t lastUpdate = 0;

#define JAS_ON 100
#define JAS_SELECTED 140
#define RYCHLOST_BLIKANI 500 //ms, jak rychle má blikat jas od JAS_SELECTED. Tedy když je zařízení ON, a je vybrané, tak by jas měl blikat mezi JAS_ON a JAS_ON + JAS_SELECTED, tedy střídání mezi 100 a 240 jasem.


void UpdateLeds(void){
	uint32_t now = millis();
	if(now - lastUpdate < 100) return; //aktualizovat jen 10x za sekundu
	lastUpdate = now;

	if(now - casZmenySelectu > TIMEOUT_SELECT) {
		SetLEDSelected(selectedDevice, false);
		selectedDevice = 0xFF; //žádné zařízení není vybrané
	}

	for(uint8_t i=0; i<3; i++) {
		uint8_t targetJas = 0;
		if(ledStates[i].deviceOn) {
			targetJas = JAS_ON;
			if(ledStates[i].selected) {
				//má blikat
				uint32_t phase = (now / RYCHLOST_BLIKANI) % 2;
				if(phase == 0) {
					targetJas += JAS_SELECTED;
				}
			}
		} else {
			if(ledStates[i].selected) {
				//má blikat mezi 0 a JAS_SELECTED
				uint32_t phase = (now / RYCHLOST_BLIKANI) % 2;
				if(phase == 0) {
					targetJas = JAS_SELECTED;
				} else {
					targetJas = 0;
				}
			} else {
				targetJas = 0;
			}
		}

		switch(i) {
			case 0:
				analogWrite(LED1, targetJas);
				break;
			case 1:
				analogWrite(LED2, targetJas);
				break;
			case 2:
				analogWrite(LED3, targetJas);
				break;
		}
	}
}

void SetLEDOn(uint8_t index, bool state) {
	if(index > 2) return;
	ledStates[index].deviceOn = state;
}
void SetLEDSelected(uint8_t index, bool state) {
	if(index > 2) return;
	ledStates[index].selected = state;
}



// =========================
//   WEBSOCKET PROTOCOL
// =========================
WebSocketsClient webSocket;
bool wsConnected = false;
uint32_t wsIdCounter = 1;

// -------------------------
//   SEND: SYNC REQUEST
// -------------------------
void requestSync(int device) {
    String msg =
      "{\"id\":" + String(wsIdCounter++) +
      ",\"type\":\"fire_event\","
      "\"event_type\":\"remote_sync_request\","
      "\"event_data\": {\"device\":" + String(device) + "}}";

    Serial.println("WS TX: " + msg);
    webSocket.sendTXT(msg);
}

// -------------------------
//   SEND: ON/OFF TOGGLE
// -------------------------
void sendToggle(int device, bool newState) {
    String msg =
      "{\"id\":" + String(wsIdCounter++) +
      ",\"type\":\"fire_event\","
      "\"event_type\":\"remote_command\","
      "\"event_data\": {"
         "\"device\": " + String(device) + ","
         "\"cmd\": \"set_onoff\","
         "\"value\": " + String(newState ? "true" : "false") +
      "}}";

    Serial.println("WS TX: " + msg);
    webSocket.sendTXT(msg);
}

// -------------------------
//   SEND: ROTATION
//   (value = +1 or -1)
// -------------------------
void sendRotate(int device, int delta) {
    String msg =
      "{\"id\":" + String(wsIdCounter++) +
      ",\"type\":\"fire_event\","
      "\"event_type\":\"remote_command\","
      "\"event_data\": {"
         "\"device\": " + String(device) + ","
         "\"cmd\": \"rotate\","
         "\"value\": " + String(delta) +
      "}}";

    Serial.println("WS TX: " + msg);
    webSocket.sendTXT(msg);
}

// ====================================================
//                  JSON PARSING HELPERS
// ====================================================

// extract integer after key:
int extractInt(String &s, const char *key) {
    int i = s.indexOf(key);
    if (i < 0) return -1;

    i = s.indexOf(":", i);
    if (i < 0) return -1;

    // find end of number
    int j = s.indexOf(",", i);
    int k = s.indexOf("}", i);
    if (j < 0 || (k < j && k > 0)) j = k;

    return s.substring(i + 1, j).toInt();
}

// extract boolean ("true"/"false", "on"/"off")
bool extractBool(String &s, const char *key) {
    int i = s.indexOf(key);
    if (i < 0) return false;

    i = s.indexOf(":", i);
    if (i < 0) return false;

    String sub = s.substring(i + 1, i + 20);

    if (sub.indexOf("true") >= 0) return true;
    if (sub.indexOf("on") >= 0) return true;

    return false;
}

// ====================================================
//                   WEBSOCKET HANDLER
// ====================================================
bool pong = false;

void onWsEvent(WStype_t type, uint8_t *payload, size_t length) {

    char buf[length + 1];
    memcpy(buf, payload, length);
    buf[length] = '\0';
    String msg = String(buf);

	if(type != 10) Serial.printf("Received event of type %d with length of %d with message:\n%s\n", type, length, msg.c_str());

    switch (type) {

        case WStype_DISCONNECTED:
            wsConnected = false;
            Serial.println("WS: Disconnected");
            break;

        case WStype_CONNECTED:
            Serial.println("WS: Connected");
            break;

        case WStype_TEXT:

            // --------------------
            //     AUTH REQUIRED
            // --------------------
            if (msg.indexOf("\"type\":\"auth_required\"") >= 0) {
                String auth =
                    "{\"type\":\"auth\",\"access_token\":\"" + haToken + "\"}";
                webSocket.sendTXT(auth);
                Serial.println("WS: Sent auth");
                break;
            }

            // --------------------
            //       AUTH OK
            // --------------------
            if (msg.indexOf("\"type\":\"auth_ok\"") >= 0) {
                wsConnected = true;
                Serial.println("WS: Auth OK");

                // subscribe to the indicator events
                String sub =
                    "{\"id\":" + String(wsIdCounter++) +
                    ",\"type\":\"subscribe_events\","
                    "\"event_type\":\"remote_indicator\"}";
                webSocket.sendTXT(sub);
                Serial.println("WS: Subscribed to remote_indicator");

                // request initial states for all 3 devices
				Serial.println("WS: Requesting initial states");
                for (int i = 0; i < 3; i++) {
                    requestSync(i);
                }

                break;
            }

            // -----------------------------------------------------
            //    HANDLE: indicator update from Home Assistant
            // -----------------------------------------------------
            if (msg.indexOf("\"event_type\":\"remote_indicator\"") >= 0) {
				Serial.println("WS: Received indicator update");

                int device = extractInt(msg, "\"device\"");
                bool on   = extractBool(msg, "\"state\"");

                if (device >= 0 && device < 3) {
                    deviceStates[device] = on;
                    SetLEDOn(device, on);
                }

                break;
            }

            break;
		case WStype_PING:
		case WStype_PONG:
			if(pong) Serial.println("pong");
			else Serial.println("ping");
			pong = !pong;
			break;

        default:
            Serial.printf("WS: Unhandled type %d\n", type);
            break;
    }
}



// SETUP A LOOP

void setup() {
	Serial.begin(115200);
	delay(3000);
	Serial.println("Hello world");

	pinMode(BTN1, INPUT_PULLUP);
	pinMode(BTN2, INPUT_PULLUP);
	pinMode(BTN3, INPUT_PULLUP);
	//pinMode(BTN4, INPUT_PULLUP);
	//pinMode(BTN4, INPUT);

	pinMode(ENC_CLK, INPUT_PULLUP);
	pinMode(ENC_DT,  INPUT_PULLUP);

	lastCLK = digitalRead(ENC_CLK);

	attachInterrupt(
		digitalPinToInterrupt(ENC_CLK),
		handleEncoder,
		CHANGE
	);

	pinMode(LED1, OUTPUT);
	pinMode(LED2, OUTPUT);
	pinMode(LED3, OUTPUT);

	analogWriteRange(255); //0-255 8 bit rozsah na PWM
	analogWriteFreq(1); //blikani zatimco se nastavuje wifi

	Serial.println("Connecting to WiFi...");
retryWifi:

	analogWrite(LED1, 255);
	analogWrite(LED2, 255);
	analogWrite(LED3, 255);

	int result = join_wifi();
	if(result == -1) {
		analogWrite(LED1, 255);
		analogWrite(LED2, 0);
		analogWrite(LED3, 255);
		delay(2000);
		Serial.println("Retrying WiFi...");
		goto retryWifi;
	}

	digitalWrite(LED1, LOW);
	digitalWrite(LED2, LOW);
	digitalWrite(LED3, LOW);
	analogWriteFreq(1000);

	Serial.println("");

	//Nastavit WS
	Serial.println("Initializing WebSocket...");
	webSocket.begin(haIp.c_str(), haPort, "/api/websocket");
    webSocket.onEvent(onWsEvent);
    webSocket.setReconnectInterval(5000);
    webSocket.enableHeartbeat(15000, 3000, 2);
	Serial.println("WebSocket initialized.\n");
}

void loop() {
	webSocket.loop();
	UpdateButtons();
	UpdateLeds();
	delay(1);
}
