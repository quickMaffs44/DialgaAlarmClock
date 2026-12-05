/*
 * Dialga Alarm Clock
 * 
 * Dialga, the Legendary “Temporal Pokémon”, is brought to life 
 * as an Arduino alarm clock project for the final project of 
 * CTCH 223/CS 207 Fall 2026. This interactive device listens 
 * to voice commands to announce the current time, flash lights, 
 * play loud sounds, and set an alarm. Future developments 
 * include better input/output components, a long battery 
 * lifespan, and a more compact, sturdy, and detailed 3D-printed 
 * shell.
 * 
 * Link to GitHub: https://github.com/quickMaffs44/DialgaAlarmClock
 * Link to project report: https://docs.google.com/document/d/1tnzAT8I6uq-LHW1s2WU3Gg_OKRBVi6kmBh4C-jXGyNo/edit?usp=sharing
 * Link to Youtube demonstration: https://youtu.be/OYMqXDp7OxQ?si=_2SLD-yJZfqo0PPg
 * 
 * Modified Nov 30, 2026 by Earl Labios
 * Modified Dec 04, 2026 by Earl Labios
 */

/*
 * =========== Dependencies =========== 
 */

// “Adafruit NeoPixel” by Adafruit 
#include <Adafruit_NeoPixel.h>

// “LiquidCrystal I2C” by Frank de Brabander
#include <LiquidCrystal_I2C.h>

// “WireData” by Brett Hagman
#include <Wire.h>

// “DFRobot_DF2301Q” by DFRobot
#include "DFRobot_DF2301Q.h"

// “NTPClient” by Fabrice Weingberg
#include <NTPClient.h>

// Built-in Wifi library for Arduino R4 Wifi
#include <WiFiS3.h>
#include <WiFiUdp.h>

// Built-in RTC library for Arduino R4 Wifi
#include "RTC.h"

// MP3 header file
#include "mp3tf16p.h"

// Header file for sensitive data
#include "arduino_secrets.h"
char ssid[] = SECRET_SSID;
char pass[] = SECRET_PASS;

/*
 * =========== Global Vars =========== 
 */

// Wifi vars
int wifiStatus = WL_IDLE_STATUS;
WiFiUDP Udp; // send and receive packets over UDP
NTPClient timeClient(Udp);
auto timeZoneOffsetHours = -6; // UPDATE TIMEZONE HERE (e.g. Saskatoon, SK is UTC-6:00, set to -6)

// RTC vars
// reference for the startTime object: (date, Month::MONTH, year, 24hour, min, sec, DayOfWeek::DAY, SaveLight::SAVING_TIME_ACTIVE)
RTCTime customStartTime = RTCTime(30, Month::JUNE, 2023, 1, 14, 50, DayOfWeek::WEDNESDAY, SaveLight::SAVING_TIME_ACTIVE); 
RTCTime startTime;
RTCTime currentTime;
RTCTime prevTime;
String meridiem;
int currHour;
int currMin;
int alarmHour;
int alarmMin;
String alarmHourStr;
String alarmMinStr;
String alarmMer;
int cursorX;
bool playAlarm = false;

// millis() vars
unsigned long bLightStartMillis;
unsigned long currentMillis;
unsigned long pageStartMillis;
const unsigned long period = 1000;

// LED strip for Flash Cannon
#define FLASH_PIN 3 
#define NUM_LEDS 8
Adafruit_NeoPixel ledstrip = Adafruit_NeoPixel(NUM_LEDS, FLASH_PIN, NEO_GRB + NEO_KHZ800);

// LCD display
LiquidCrystal_I2C lcd(0x27, 16, 2); // 16 columns, 2 rows
bool bLight;
int currPage = 1;

// MP3 Player vars
#define MP3_RX 1 // MP3_RX receives signals from Arduino's TX pin 1 
#define MP3_TX 0 // MP3_TX transmits signals into Arduino's RX pin 0 
MP3Player mp3(MP3_TX, MP3_RX);
int myVol = 22;

// Define sound effect file numbers
// Sound effects for numbers 1-15 is the same file number as itself
#define TWENTY 16
#define THIRTY 17
#define FORTY 18
#define FIFTY 19
#define MER_AM 20
#define MER_PM 21
#define MOVE1_ROAR_OF_TIME_END 23
#define MOVE1_ROAR_OF_TIME_START 24
#define MOVE2_FLASH_CANNON 25
#define MOVE3_METAL_SOUND 26
#define MOVE4_PSYCH_UP 27
#define MOVE5_DESPACITO 28
#define SPEECH_IT_IS 29
#define SPEECH_O 22
#define SPEECH_CLOCK 30
#define SPEECH_TEEN 31
#define STATE_SLEEP 32
#define STATE_WAKEUP 33

// DFRobot I2C communication
DFRobot_DF2301Q_I2C DFRobot;
uint8_t wakeTime;


/*
 * =========== Main Functions =========== 
 */

void setup() {
  Serial.begin(115200);
  while (!Serial); // wait for Serial

  // Init LED strip
  ledstrip.begin();
  setStripColor(10, 10, 10);

  // Init LCD display
  lcd.init();
  lcd.clear();
  lcd.noBacklight();
  bLight = false;
  lcd.home();

  // Init MP3
  mp3.initialize();

  // Init DFRobot sensor
  while( !( DFRobot.begin() ) ){
    Serial.println("DFRobot connection failed");
    delay(3000);
  }
  Serial.println("DFRobot ready.");

  // DFRobot set up
  DFRobot.setVolume(6); // 1-7
  DFRobot.setMuteMode(1); // 0:Voice on, 1:Voice off/Mute
  DFRobot.setWakeTime(30); // seconds

  // Display wake time
  wakeTime = DFRobot.getWakeTime();
  Serial.print("wakeTime = ");
  Serial.println(wakeTime);

  // Enter state
  DFRobot.playByCMDID(23); // 23:Sleep, 1:Wake

  // Wifi connection setup start
  connectToWiFiAttempt(); // will try to connect to WiFi for 5 seconds
  RTC.begin();

  // Choose between online or offline mode
  if (wifiStatus == WL_CONNECTED) { // Online mode
    Serial.println("\nStarting connection to server...");
    timeClient.begin();
    timeClient.update();

    // Get the current date and time from an NTP server and convert
    // it to UTC by passing the time zone offset in hours.
    auto unixTime = timeClient.getEpochTime() + (timeZoneOffsetHours * 3600);
    Serial.print("Unix time = ");
    Serial.println(unixTime);
    RTCTime timeToSet = RTCTime(unixTime);
    RTC.setTime(timeToSet);
  
    // Retrieve the date and time from the RTC and print them
    RTC.getTime(currentTime); 
    Serial.println("The RTC was just set to: " + String(currentTime));
    
  } else { // Offline mode
    startTime = customStartTime;
    RTC.setTime(startTime); // set time as the startTime object
    RTC.getTime(currentTime); 
    Serial.println("The RTC was just set to: " + String(currentTime));
  }

  // Reset LED to indicate setup was successful
  setStripColor(0, 0, 0);
}


void loop() {
  // Get current time
  currentMillis = millis();
  RTC.getTime(currentTime); 
  processUnixTime();

  // Display current time if changed
  if (prevTime.getMinutes() != currMin) {
    Serial.print("It is " + String(currHour) + ":");
    if (currMin < 10) {
      Serial.print("0");
    }
    Serial.println(String(currMin) + meridiem);
  }

  // Turn off the backlight after the duration of wakeTime
  if (bLight == true) {
    if (currPage < 3) { // not setting an alarm
      // Screen timeout
      if (currentMillis - bLightStartMillis >= (wakeTime * 1000) - 1500) {
        lcd.noBacklight();
        bLight = false;
      }
  
      // Switch LCD page every 4 seconds
      if (currentMillis - pageStartMillis >= 4000) {
        // switch page
        if (currPage == 1) {
          lcd.clear();
          lcd.home();
          lcd.print("1) Roar of Time");
          lcd.setCursor(0, 1);
          lcd.print("2) Flash Cannon");
          currPage = 2;
        } else if (currPage == 2) {
          lcd.clear();
          lcd.home();
          lcd.print("3) Metal Sound");
          lcd.setCursor(0, 1);
          lcd.print("4) Psych Up");
          currPage = 1;
        }
        pageStartMillis = millis(); // reset pageStartMillis
      }
    }
  }

  // Trigger alarm when playAlarm is true
  if (playAlarm) {
    playAlarmFunc();
  }

  // Get and display command ID
  uint8_t CMDID = 0;
  CMDID = DFRobot.getCMDID();
  if(0 != CMDID) {
    Serial.print("CMDID = ");
    Serial.println(CMDID);
  }
  
  // Main Switch Statement
  /* Take actions based on command ID
   *  CMDID   Voice Command
   *  case 1: "Dialga"
   *  case 5: "Roar of time"
   *  case 6: "Flash cannon"
   *  case 7: "Metal sound"
   *  case 8: "Psych up"
   *  case 9: "Play Despacito"
   *  case 10: "Time up"
   *  case 11: "Time down"
   *  case 12: "Time set"
   *  case 13: "Clear alarm"
   */
  switch(CMDID) {
    case 1: // Wake
      awaken();
      break;
      
    case 5: // Roar of Time
      roarOfTime();
      break;
      
    case 6: // Flash Cannon
      flashCannon();
      break;
      
    case 7: // Metal Sound
      metalSound();
      break;

    case 8: // Psych Up
      psychUp();
      break;
      
    case 9: // Play Despacito
      playDespacito();
      break;

    case 10: // Time Up
      alarmInc();
      break;
    case 11: // Time Down
      alarmDec();
      break;
    case 12: // Time Set
      alarmSet();
      break;

    case 13: // Clear Alarm
      clearAlarm();
      break;
  }

  // update previous time
  prevTime = currentTime;
  delay(300);
}


/*
 * =========== Helper Functions =========== 
 */

// # Awaken
// Turns on the LCD screen and starts the page cycling timer
void awaken() {
  Serial.println("Awakened");
  //mp3.playTrackNumber(STATE_WAKEUP, myVol, false); // removed because it was lagging the whole system

  lcd.backlight();
  bLight = true;
  bLightStartMillis = millis();
  pageStartMillis = millis();
  currPage = 1;
}

// # Roar of Time
// Announces the current time with sound effects
void roarOfTime() {
  Serial.println("Roar of Time");
      
  processUnixTime();
  
  // Print and say current time
  Serial.print("It is " + String(currHour) + ":");
  if (currMin < 10) {
    Serial.print("0");
  }
  Serial.println(String(currMin) + meridiem);
  
  mp3.playTrackNumber(MOVE1_ROAR_OF_TIME_START, myVol, false);
  delay(6000);//delay(5800);
  
  sayTime(currHour, currMin, meridiem, myVol); // delays embedded

  // Play rewind time SFX
  mp3.playTrackNumber(MOVE1_ROAR_OF_TIME_END, myVol, false);
      
}

// # Flash Cannon
// Plays a charging and firing sound effect with an LED animation
void flashCannon() {
  Serial.println("Flash Cannon");
  mp3.playTrackNumber(MOVE2_FLASH_CANNON, myVol, false);
  delay(800);

  flashCannonLEDAnim();
}

// # Metal Sound
// Plays a metal clanging sound effect
void metalSound() {
  Serial.println("Metal Sound");
  mp3.playTrackNumber(MOVE3_METAL_SOUND, myVol, false);
  delay(2000);
}

// # Psych Up
// Activates and initializes the alarm setting interface on the LCD
void psychUp() {
  Serial.println("Psych Up");

  // activate alarm setting menu
  lcd.backlight();
  bLight = true;
  currPage = 3;
  DFRobot.setMuteMode(0); // 0:false, 1:true

  // init alarm vars
  processUnixTime();
  alarmHour = currHour;
  alarmMin = currMin;
  alarmMer = meridiem;
  cursorX = 1;
  setAlarmScreenStrings();
  
  updateAlarmScreen();
  lcd.cursor();
  lcd.blink();
  lcd.setCursor(cursorX,0);
}

// # Play Despacito
// Plays a snippet of the song "Despacito"
void playDespacito() {
  Serial.println("Play Despacito");
  mp3.playTrackNumber(MOVE5_DESPACITO, myVol, false);
  delay(2000);
}

// # Alarm Increment
// Increment hour or minute or switch between AM or PM for the alarm
void alarmInc() {
  Serial.println("Time up");

  if (bLight == true) {
    if (currPage == 3) {
      alarmHour++;
      if (alarmHour > 12) {
        alarmHour = 1;
      }
    } else if (currPage == 4) {
      alarmMin++;
      if (alarmMin > 59) {
        alarmHour = 0;
      }
    } else if (currPage == 5) {
      if (alarmMer == "AM") {
        alarmMer = "PM";
      } else {
        alarmMer = "AM";
      }
    }

    setAlarmScreenStrings();
    updateAlarmScreen();
    lcd.setCursor(cursorX,0);
  }
}

// # Alarm Decrement
// Decrement hour or minute or switch between AM or PM for the alarm
void alarmDec() {
  Serial.println("Down");
  
  if (bLight == true) {
    if (currPage == 3) {
      alarmHour--;
      if (alarmHour < 1) {
        alarmHour = 12;
      }
    } else if (currPage == 4) {
      alarmMin--;
      if (alarmMin < 0) {
        alarmHour = 59;
      }
    } else if (currPage == 5) {
      if (alarmMer == "AM") {
        alarmMer = "PM";
      } else {
        alarmMer = "AM";
      }
    }

    setAlarmScreenStrings();
    updateAlarmScreen();
    lcd.setCursor(cursorX,0);
  }
}

// # Alarm Set
// Advances the alarm setting menu, sets the alarm after setting the meridiem on page 5, and resets the LCD screen
void alarmSet() {
  Serial.println("Set");
  if (bLight == true) {
    if (currPage == 3 || currPage == 4) {
      currPage++;
      cursorX += 3;
      updateAlarmScreen();
      lcd.setCursor(cursorX,0);
    } else if (currPage == 5) {
      // finish set alarm
      currPage++;
      setAlarm(alarmHour, alarmMin, alarmMer);
      mp3.playTrackNumber(MOVE4_PSYCH_UP, myVol, false);
      DFRobot.setMuteMode(1); // turn off voice

      // show message of alarm set
      updateAlarmScreen();
      lcd.setCursor(9,0);
      lcd.print("       ");
      lcd.setCursor(0,1);
      lcd.print("Alarm Set!      ");
      lcd.noCursor();
      lcd.noBlink();
      
      delay(4000);

      // turn off screen
      lcd.noBacklight();
      bLight = false;
    }
  }
}

// # Clear Alarm
// Sets alarm callback to no function
void clearAlarm() {
  RTCTime alarmTime;
  alarmTime.setHour(0);
  alarmTime.setMinute(0);

  AlarmMatch matchTime;
  
  RTC.setAlarmCallback(0, alarmTime, matchTime);
  Serial.println("Alarm deactivated");

  // Play SFX
  mp3.playTrackNumber(MOVE4_PSYCH_UP, myVol, false);

  // Turn on LCD
  lcd.backlight();
  bLight = true;
  currPage = 10;

  // Display message on LCD
  lcd.clear();
  lcd.home();
  lcd.print("Alarm");
  lcd.setCursor(0,1);
  lcd.print("deactivated.");

  delay(3000);

  // Go back to cycling the pages on the main menu
  bLightStartMillis = millis();
  currPage = 1;
}

// # Set Alarm Screen Strings
// Sets the String versions of alarmHour and alarmMin
void setAlarmScreenStrings() {
  if (alarmHour < 10) {
    alarmHourStr = "0";
  } else {
    alarmHourStr = "";
  }
  if (alarmMin < 10) {
    alarmMinStr = "0";
  } else {
    alarmMinStr = "";
  }
  alarmHourStr += String(alarmHour);
  alarmMinStr += String(alarmMin);
}

// # Update Alarm Screen
// Updates the alarm screen on LCD to the current alarm time
void updateAlarmScreen() {
  // Update screen
  lcd.clear();
  lcd.home();
  lcd.print(alarmHourStr + ":" + alarmMinStr + " " + alarmMer);
  
  lcd.setCursor(10,0);
  lcd.print("TimeUp");//6
  lcd.setCursor(8,1);
  lcd.print("TimeDown");// 8
  lcd.setCursor(0,1);
  lcd.print("TimeSet");// 7
}

// # Set Alarm
// Applies the alarm callback to the alarm function and alarm time (only 1 alarm can be set)
void setAlarm(int thisHour, int thisMin, String thisMer) {

  // Convert 12 hour clock to 24 hour clock
  if (thisMer == "PM") {
    thisHour += 12;
  } else if (thisHour == 12) {
    thisHour = 0;
  }
  
  RTCTime alarmTime;
  alarmTime.setHour(thisHour);
  alarmTime.setMinute(thisMin);

  AlarmMatch matchTime;
  matchTime.addMatchHour();
  matchTime.addMatchMinute();

  RTC.setAlarmCallback(alarmCallback, alarmTime, matchTime);
  setAlarmScreenStrings();
  Serial.println("Alarm set for: " + alarmHourStr + ":" + alarmMinStr + " " + alarmMer);
}

// # Play Alarm Function
// Plays the alarm animations/sequence, a combination of Dialga's moves
void playAlarmFunc() {
  // turn on lights like Flash Cannon
  for (int i = 0; i < 50; i++) {
    setStripColor(i, i, i);
    delay(25);
  }
  setStripColor(5, 5, 5);
  delay(400);
  for (int i = 200; i > 100; i -= 5) {
    setStripColor(i, i, i);
    delay(20);
  }
  // say the current time like Roar of Time
  processUnixTime();
  // Print and say current time
  Serial.print("It is " + String(currHour) + ":");
  if (currMin < 10) {
    Serial.print("0");
  }
  Serial.println(String(currMin) + meridiem);
  mp3.playTrackNumber(MOVE1_ROAR_OF_TIME_START, myVol, false);
  delay(6000);//delay(5800);
  sayTime(currHour, currMin, meridiem, myVol); // delays embedded

  // play metal clanging sounds like Metal Sound
  for (int i = 0; i < 3; i++) {
    mp3.playTrackNumber(MOVE3_METAL_SOUND, myVol, false);
    delay(3000);
  }

  // Play rewind time SFX
  mp3.playTrackNumber(MOVE1_ROAR_OF_TIME_END, myVol, false);
  
  delay(1000);

  // Turn off lights, twice to make sure they're completely off
  setStripColor(0, 0, 0);
  setStripColor(0, 0, 0);

  playAlarm = false;
}


// # Alarm Callback
// An intermediate function that sets the playAlarm variable to true at the alarm time
void alarmCallback() {
  playAlarm = true;
}

// # Process Unix Time
// Converts Unix Time to [hour:minute meridiem] format
void processUnixTime() {
  // Get current time and set time vars
  meridiem = "AM";
  if (currentTime.getHour() > 12) {
    meridiem = "PM";
  }
  currHour = ((currentTime.getHour() + 11) % 12) + 1;
  currMin = currentTime.getMinutes();
}

// # Debug Say Time
// Used for debugging the sayTime() function
void debugSayTime(int hour, int minute) {
  RTCTime startTime(30, Month::JUNE, 2023, hour, minute, 00, DayOfWeek::WEDNESDAY, SaveLight::SAVING_TIME_ACTIVE);
  RTC.setTime(startTime); // set time as the startTime object
  RTC.getTime(currentTime); 
  Serial.println("The RTC was just set to: " + String(currentTime));
  
  // Get current time and set time vars
  RTC.getTime(currentTime); 
  meridiem = "AM";
  if (currentTime.getHour() > 12) {
    meridiem = "PM";
  }
  currHour = ((currentTime.getHour() + 11) % 12) + 1;
  currMin = currentTime.getMinutes();

  sayTime(currHour, currMin, meridiem, myVol); // delays embedded
}

// # Say Time
// Says the current time
void sayTime(int hour, int mins, String mer, int vol) {
  // Say "It is-"
  mp3.playTrackNumber(SPEECH_IT_IS, vol, false);
  delay(1000);//delay(600);
  
  // Say the hour
  if (hour <= 12) {
    mp3.playTrackNumber(hour, vol, false);
  } else {
    Serial.print("Hour out of bounds");
    return;
  }
  delay(1000);

  // Say the minutes
  sayMins(mins, vol); // delays embedded

  // Say meridiem
  if (mer == "am") {
    // say "am"
    mp3.playTrackNumber(MER_AM, vol, false);
  } else {
    // say "pm"
    mp3.playTrackNumber(MER_AM, vol, false);
  }
  delay(1000);//delay(960);
}

// # Say Minutes
// Handles saying the minutes portion of the time
void sayMins(int mins, int vol) {
  if (mins >= 10 && mins <= 15) { // special cases 10-15
    mp3.playTrackNumber(mins, vol, false);
    delay(1100);
    return;
  } 
  
  if (mins >= 50) { // cases by tens
    // say "fifty"
    mp3.playTrackNumber(FIFTY, vol, false);
    delay(1000);//delay(565);
  } else if (mins >= 40) {
    // say "forty"
    mp3.playTrackNumber(FORTY, vol, false);
    delay(1000);//delay(660);
  } else if (mins >= 30) {
    // say "thirty"
    mp3.playTrackNumber(THIRTY, vol, false);
    delay(1000);//delay(560);
  } else if (mins >= 20) {
    // say "twenty"
    mp3.playTrackNumber(TWENTY, vol, false);
    delay(1000);//delay(710);
  } else if (mins < 10) {
    // say "O"
    mp3.playTrackNumber(SPEECH_O, vol, false);
    delay(1000);//delay(310);
    
    if (mins == 0) { // say "-clock"
      mp3.playTrackNumber(SPEECH_CLOCK, vol, false);
      delay(1000);//delay(610);
      return;
    }
  }

  if (mins % 10 != 0) {
      // say the last digit
      mp3.playTrackNumber((mins % 10), vol, false);
      delay(1000);//delay(785);
  } 

  if (mins >= 16 && mins <= 19) {
    // say "teen"
    mp3.playTrackNumber(SPEECH_TEEN, vol, false);
    delay(1000);//delay(830);
  }
}

// # Print Wifi Status
// Prints WiFi details to Serial
void printWifiStatus() {
  // print the SSID of the network you're attached to:
  Serial.print("SSID: ");
  Serial.println(WiFi.SSID());

  // print your board's IP address:
  IPAddress ip = WiFi.localIP();
  Serial.print("IP Address: ");
  Serial.println(ip);

  // print the received signal strength:
  long rssi = WiFi.RSSI();
  Serial.print("signal strength (RSSI):");
  Serial.print(rssi);
  Serial.println(" dBm");
}

// # Connect to Wifi Attempt
// Attempts to connect to Wifi for 5 seconds
void connectToWiFiAttempt(){
  // check for the WiFi module:
  if (WiFi.status() == WL_NO_MODULE) {
    Serial.println("Communication with WiFi module failed!");
    // don't continue
    while (true);
  }

  String fv = WiFi.firmwareVersion();
  if (fv < WIFI_FIRMWARE_LATEST_VERSION) {
    Serial.println("Please upgrade the firmware");
  }

  // attempt to connect to WiFi network i times:
  for(int i = 0; i < 1; i++) {
    Serial.print("Attempt " + String(i + 1) + " to connect to SSID: ");
    Serial.println(ssid);
    // Connect to WPA/WPA2 network. Change this line if using open or WEP network:
    wifiStatus = WiFi.begin(ssid, pass);
  
    // wait 5 seconds for connection:
    delay(5000);
    
    
    if (wifiStatus == WL_CONNECTED) {
      Serial.println("Connected to WiFi");
      printWifiStatus();
      return;
    }
  }

  // no wifi detected
  Serial.println("No Wifi detected.");
}

// # Flash Cannon LED Animation
// Plays lights animation for Flash Cannon
void flashCannonLEDAnim() {
  for (int i = 0; i < 50; i++) {
    setStripColor(i, i, i);
    delay(25);
  }
  setStripColor(5, 5, 5);
  delay(400);
  for (int i = 200; i > 100; i -= 5) {
    setStripColor(i, i, i);
    delay(20);
  }
  delay(500);
  setStripColor(0, 0, 0);
  setStripColor(0, 0, 0);
}

// # Set Strip Color
// Sets LED strip color with RGB values
void setStripColor(int r, int g, int b) {
  for (int i = 1; i < NUM_LEDS; i++) { // Note: i is initialized to 1 to exclude the fried LED pixel at index 0
    ledstrip.setPixelColor(i, ledstrip.Color(r, g, b));
  }
  ledstrip.show();
}
