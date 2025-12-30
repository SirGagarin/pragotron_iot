#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ESP32Time.h>

#define MINUTES_DAY 1440

enum DisplayMode { CLEAN,
                   TIMETABLE,
                   CLOCK,
                   DEMO };

struct ClockTime {
  byte hour;
  byte minute;
  uint16_t minutesSinceMidnight;

  void setFromTime(byte hour, byte minute) {
    this->hour = hour;
    this->minute = minute;
    this->minutesSinceMidnight = this->hour * 60 + this->minute;
  }

  void setFromTime(ClockTime &clockTime) {
    setFromTime(clockTime.hour, clockTime.minute);
  }

  void setFromMinutesSinceMidnight(uint16_t minutesSinceMidnight) {
    this->minutesSinceMidnight = minutesSinceMidnight;
    this->hour = this->minutesSinceMidnight / 60;
    this->minute = this->minutesSinceMidnight % 60;
  }

  uint16_t incrementTime(int minutesIncrement) {
    int minutesSinceMidnight = this->minutesSinceMidnight + minutesIncrement;
    if (minutesSinceMidnight >= MINUTES_DAY) minutesSinceMidnight = 0;
    if (minutesSinceMidnight < 0) minutesSinceMidnight = MINUTES_DAY - 1;
    this->setFromMinutesSinceMidnight(minutesSinceMidnight);
  }

  void toString(char *text) {
    sprintf(text, "%02d:%02d", this->hour, this->minute);
  }

  String toString() {
    char *text;
    sprintf(text, "%02d:%02d", this->hour, this->minute);
    return text;
  }

  bool operator==(ClockTime &clockTime) {
    return this->minutesSinceMidnight == clockTime.minutesSinceMidnight;
  }
} realTime, displayTime;

// Network credentials
const char *ssid = "<notingit>";
const char *password = "<notingit>";

const byte reclaimPin = 4,  // connected to ~MR of 74HC595
  clockPin = 5,             // connected to SH_CP of 74HC595
  latchPin = 6,             // connected to ST_CP of 74HC595
  enablePin = 7,            // connected to ~OE of 74HC595
  dataPin = 8;              // connected to DS of 74HC595

const byte maxModulePos = 40,
  switchInterval = 4000,    // How long to wait before all modules are set
  timeCheckInterval = 1000; // Time between consecutive checks of RTC

const byte moduleCodes[40] = {
  0b11100000,
  0b11010000,
  0b10110000,
  0b01110000,
  0b11001000,
  0b10101000,
  0b01101000,
  0b10011000,
  0b01011000,
  0b00111000,
  0b11000100,
  0b10100100,
  0b01100100,
  0b10010100,
  0b01010100,
  0b00110100,
  0b10001100,
  0b01001100,
  0b00101100,
  0b00011100,
  0b11000010,
  0b10100010,
  0b01100010,
  0b10010010,
  0b01010010,
  0b00110010,
  0b10001010,
  0b01001010,
  0b00101010,
  0b00011010,
  0b10000110,
  0b01000110,
  0b00100110,
  0b00010110,
  0b00001110,
  0b11000001,
  0b10100001,
  0b01100001,
  0b10010001,
  0b01010001
};

const char *modes[] = {
  "Czy&#x15b;&#x107;",
  "Relacja",
  "Zegar",
  "Demo"
};
const byte modesCnt = 4;

const char *stations1[] = {
  "(pusta)",
  "BYDGOSZCZ G&#x141;",
  "S&#x141;UPSK",
  "BIELSKO-BIA&#x141;A",
  "CZ&#x118;STOCHOWA",
  "GDYNIA G&#x141;.",
  "HEL",
  "E&#x141;K",
  "JELENIA G&#xd3;RA",
  "CHE&#x141;M",
  "KATOWICE",
  "KUTNO",
  "K&#x141;ODZKO G&#x141;.",
  "KO&#x141;OBRZEG",
  "KOLUSZKI",
  "KRYNICA",
  "KRAK&#xd3;W G&#x141;.",
  "ZGORZELEC",
  "WARSZAWA GDA&#x143;.",
  "LUBLIN G&#x141;.",
  "&#x141;OWICZ G&#x141;.",
  "W&#x141;ADYS&#x141;AWOWO",
  "PRZEMY&#x15a;L",
  "POZNA&#x143; G&#x141;.",
  "OPOCZNO",
  "OLSZTYN",
  "OSTR&#xd3;W WLK.",
  "DRZEWICA",
  "SIERADZ",
  "SZCZECIN",
  "TORU&#x143; G&#x141;.",
  "USTKA",
  "WARSZAWA WSCH.",
  "WROC&#x141;AW G&#x141;.",
  "ZAG&#xd3;RZ",
  "ZAKOPANE",
  "ZDU&#x143;SKA WOLA",
  "SUWA&#x141;KI",
  "&#x15a;WINOUJ&#x15a;CIE",
  "TERESPOL"
};

const char *stations2[] = {
  "(pusta)",
  "BIA&#x141;YSTOK",
  "BYDGOSZCZ",
  "CZ&#x118;STOCHOWA",
  "GRUDZI&#x104;DZ",
  "INOWROC&#x141;AW",
  "ZDU&#x143;SKA WOLA KARSZNICE",
  "KALISZ",
  "I&#x141;AWA",
  "KOLUSZKI",
  "KONIN",
  "&#x141;ASK",
  "KUTNO",
  "&#x141;&#x118;CZYCA",
  "G&#x141;OWNO",
  "&#x141;&#xd3;D&#x179; CHOJNY",
  "&#x141;&#xd3;D&#x179; FABRYCZNA",
  "&#x141;&#xd3;D&#x179; OLECH&#xd3;W",
  "&#x141;&#xd3;D&#x179; WIDZEW",
  "OLSZTYN G&#x141;.",
  "MALBORK",
  "OSTR&#xd3;W WLK.",
  "PABIANICE",
  "PIOTRK&#xd3;W TRYB.",
  "P&#x141;OCK",
  "RADOM",
  "RADOMSKO",
  "RZESZ&#xd3;W",
  "SIERADZ",
  "&#x141;&#xd3;D&#x179; &#x17b;ABIENIEC",
  "SKAR&#x17b;YSKO KAM.",
  "SKIERNIEWICE",
  "CHOCISZEW",
  "TOMASZ&#xd3;W MAZ.",
  "TORU&#x143; G&#x141;.",
  "WARSZAWA CENTR.",
  "OZORK&#xd3;W",
  "ZDU&#x143;SKA WOLA",
  "ZGIERZ",
  "&#x17b;AGA&#x143;"
};

const byte demoRelations[][2] = {
  { 1, 13 },   // Bydgoszcz via Leczyca
  { 4, 9 },    // Czestochowa via Koluszki
  { 5, 2 },    // Gdynia via Bydgoszcz
  { 0, 14 },   // Glowno
  { 10, 23 },  // Katowice via Piotrkow
  { 16, 33 },  // Krakow via Tomaszow
  { 11, 38 },  // Kutno via Zgierz
  { 20, 29 },  // Lowicz via Lodz Zabieniec
  { 0, 16 },   // Lodz Fabryczna
  { 0, 18 },   // Lodz Widzew
  { 26, 28 },  // Ostrow via Sieradz
  { 0, 36 },   // Ozorkow
  { 0, 22 },   // Pabianice
  { 0, 24 },   // Plock
  { 23, 7 },   // Poznan via Kalisz
  { 28, 37 },  // Sieradz via Zdunska Wola
  { 0, 30 },   // Skarzysko via Koluszki
  { 29, 12 },  // Szczecin via Kutno
  { 30, 12 },  // Torun via Kutno
  { 32, 31 },  // Warszawa via Skierniewice
  { 35, 33 },  // Zakopane via Krakow
  { 36, 22 }   // Zdunska Wola via Pabianice
};

const byte demosCnt = 22;

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html>
<head>
  <title>Pragotron IoT</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
	<style>
    html { font-family: sans-serif; display: inline-block; margin: 0px auto; text-align: center; background-color: #b0b0a9;}
		h1 {font-size: 2.4rem;}
		body {max-width: 600px; margin:0px auto; padding-bottom: 25px;}
		form {width: 100%; font-size: 2.0rem;}
		div {padding: 10px;}
		.form-input {padding: 10px; font-size: 2.0rem; color: #ffffee; background-color: #0e0e10;}
		.form-combo {width: 80%; margin: 0px auto;}
		.form-button {font-size: 1.8rem; padding: 10px; margin-top: 30px; aspect-ratio: 1; color: #ffffee; background-color: #cc6600; border-radius: 10px;}
		label {display: block; font-size: 1.5rem; padding: 5px; text-transform: uppercase;}
	</style>
</head>
<body>
  <h1>PRAGOTRON IoT</h1>
  <form action="/">
		<div>
      <label for="mode">Tryb pracy</label>
      <select id="mode" name="mode" class="form-input form-combo">
			%MODEOPTIONS%
      </select>
		</div>
    <div>
      <label for="mode">Stacja 1</label>
      <select id="station1" name="station1" class="form-input form-combo">
			%STATION1OPTIONS%
      </select>
		</div>
    <div>
      <label for="mode">Stacja 2</label>
      <select id="station2" name="station2" class="form-input form-combo">
			%STATION2OPTIONS%
      </select>
		</div>
    <div>
			<label for="hour" class="form-label">Godzina</label>
			<input id="hour" name="hour" type="number" min="0" max="23" step="1" value="%HOUR%" class="form-input"> . <input id="minutes" name="minutes" type="number" min="0" max="59" step="1" value="%MINUTES%" class="form-input">
		</div>
    <div>
			<input type="submit" value="Ustaw" class="form-button">
		</div>
  </form>
</body>
</html>
)rawliteral";

DisplayMode currMode = CLEAN;  // Current display mode
byte
  currStation1 = 0,  // Current position of station 1 module
  currStation2 = 0;  // Current position of station 2 module
boolean change = false, isSwitching = false;

uint32_t clockOpMillis = 0, switchingMilis = 0;

ESP32Time rtc(0);  // offset in seconds GMT+1

// Set web server port number to 80
AsyncWebServer server(80);

String header;

void setup() {
  delay(1000);  // wait for the PSU to stabilize
  Serial.begin(9600);
  randomSeed(analogRead(0));
  pinMode(reclaimPin, OUTPUT);
  pinMode(clockPin, OUTPUT);
  pinMode(latchPin, OUTPUT);
  pinMode(enablePin, OUTPUT);
  pinMode(dataPin, OUTPUT);
  disableAndClean();
  //setupWebserver();
  display(1,1,1,1);
}


void loop() {
  updateDisplay();
}


void updateDisplay() {
  if (isSwitching) {
    if ((millis() - switchingMilis) >= switchInterval)
    // By now all modules should be at correct positions. Again disable and clean registers
      isSwitching = false;
      disableAndClean();
      Serial.println("Switching stopped");
  }
  if (change) {
    change = false;
    Serial.println("Applying changes:");
    Serial.print("Mode: ");
    Serial.println(currMode);
    Serial.print("Station1: ");
    Serial.println(currStation1);
    Serial.print("Station2: ");
    Serial.println(currStation2);
    Serial.print("Time: ");
    Serial.print(displayTime.toString());
    switch (currMode) {
      case CLEAN:
        currStation1 = 0;
        currStation2 = 0;
        displayTime.setFromTime(0, 0);
          display(currStation1, currStation2, displayTime.hour, displayTime.minute);
        break;
      case CLOCK:
        currStation1 = 0;
        currStation2 = 0;
        displayClockMode();
        break;
      case TIMETABLE:
        display(currStation1, currStation2, displayTime.hour, displayTime.minute);
        break;
    }
  }
  else {
    switch (currMode)
    {
      case CLOCK:
        displayClockMode();
        break;
      case DEMO:
        displayDemoMode();
        break;
    }
  }
}

void displayClockMode() {
  if ((millis() - clockOpMillis) < timeCheckInterval)
    return;
  realTime.setFromTime(rtc.getHour(true), rtc.getMinute());
  if (displayTime == realTime)
    return;
  displayTime.setFromTime(realTime);
  Serial.print("Displaying new time ");
  Serial.println(displayTime.toString());
  display(currStation1, currStation2, displayTime.hour, displayTime.minute);
}

void displayDemoMode() {
}

String formatOptionList(const char *optionValues[], byte valuesCnt, byte selectedOption) {
  String options = "";
  for (int i = 0; i < valuesCnt; i++) {
    options += "<option value=\"" + String(i) + "\"" + (i == selectedOption ? " selected" : "") + ">" + optionValues[i] + "</option>";
  }
  return options;
}

String processor(const String &var) {
  if (var == "MODEOPTIONS") {
    return formatOptionList(modes, modesCnt, currMode);
  }
  if (var == "STATION1OPTIONS") {
    return formatOptionList(stations1, maxModulePos, currStation1);
  }
  if (var == "STATION2OPTIONS") {
    return formatOptionList(stations2, maxModulePos, currStation2);
  }
  if (var == "HOUR") {
    return String(displayTime.hour);
  }
  if (var == "MINUTES") {
    return String(displayTime.minute);
  }
  return String();
}

void setupWebserver() {
  WiFi.softAP(ssid, password);
  delay(100);
  IPAddress Ip(0, 0, 0, 0); // Change IP !!!
  IPAddress NMask(255, 255, 255, 0);
  WiFi.softAPConfig(Ip, Ip, NMask);
  Serial.print("New static address: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    processRequest(request);
    request->send(200, "text/html", index_html, processor);
  });

  server.begin();
}


byte processByteParam(AsyncWebServerRequest *request, const char *paramName, const byte currValue) {
  byte newValue;
  if (request->hasParam(paramName)) {
    newValue = request->getParam(paramName)->value().toInt();
    if (newValue != currValue) {
      change = true;
      return newValue;
    }
  }
  return currValue;
}

void processRequest(AsyncWebServerRequest *request) {
  change = false;
  currMode = static_cast<DisplayMode>(processByteParam(request, "mode", currMode));
  currStation1 = processByteParam(request, "station1", currStation1);
  currStation2 = processByteParam(request, "station2", currStation1);
  byte hour = processByteParam(request, "hour", displayTime.hour);
  byte minute = processByteParam(request, "minutes", displayTime.minute);
  displayTime.setFromTime(hour, minute);
}


void display(byte station1, byte station2, byte hour, byte minutes) {
  byte pos1, pos2, pos3;
  timeToModulePos(hour, minutes, pos1, pos2, pos3);
  byte data[] = { moduleCodes[station1 % maxModulePos],
                  moduleCodes[station2 % maxModulePos],
                  moduleCodes[pos1],
                  moduleCodes[pos2],
                  moduleCodes[pos3] };
  Serial.print("Display start using codes: ");
  Serial.println(data[0]);
  Serial.println(data[1]);
  Serial.println(data[2]);
  Serial.println(data[3]);
  Serial.println(data[4]);
  // Ensure outputs are disabled and clean registers
  disableAndClean();
  shiftData(data, 5);
  // Turn on relays, start switching
  digitalWrite(enablePin, LOW);
  switchingMilis = millis();
  isSwitching = true;
}


void timeToModulePos(byte hour, byte minutes, byte &pos1, byte &pos2, byte &pos3) {
  //In case of numerical modules, values allways start at 1 and 0 is on the last position
  pos1 = hour % 24;
  if (pos1 == 0) pos1 = 25;
  pos2 = (minutes % 60) / 10;
  if (pos1 == 0) pos2 = 10;
  pos3 = minutes % 10;
  if (pos1 == 0) pos3 = 10;
}


void disableAndClean() {
  digitalWrite(enablePin, HIGH);
  digitalWrite(reclaimPin, LOW);
  digitalWrite(reclaimPin, HIGH);
}


void shiftData(byte *data, byte byteCnt) {
  digitalWrite(dataPin, LOW);
  digitalWrite(clockPin, LOW);
  digitalWrite(latchPin, LOW);
  for (int i = 0; i < byteCnt; i++) {
    shiftOutSlowed(dataPin, clockPin, LSBFIRST, data[i]);
    Serial.print("Sending ");
    Serial.println(data[i]);
  }
  digitalWrite(latchPin, HIGH);
}

void shiftOutSlowed(uint8_t dataPin, uint8_t clockPin, uint8_t bitOrder, uint8_t val)
{
  uint8_t i;
  
  digitalWrite(clockPin, LOW);

  for (i = 0; i < 8; i++)  {
    if (bitOrder == LSBFIRST) {
      digitalWrite(dataPin, val & 1);
      val >>= 1;
    } else {  
      digitalWrite(dataPin, (val & 128) != 0);
      val <<= 1;
    }
      
    delayMicroseconds(10); 
    digitalWrite(clockPin, HIGH);
    delayMicroseconds(10); 
    digitalWrite(clockPin, LOW);    
  }
}