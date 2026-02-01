//******************************************************************************************
//  File: smartthings_arduino_anything.ino
//  Authors: Matthew Parker
//
//  Do you need a generic approach to running devices using an andruino and connecting this
//  to smartthings edge driver. Then this is the project for you.
//
//******************************************************************************************
//Declare each Device that is attached to the Arduino
//  Notes: - For each device, there is typically a corresponding child device defined in your
//           SmartThings Edge Driver.
//         - Up to 8 multiple devices can connect, allow for other devices, they all are
//           provided with updates.
//         - All commands are managed through JSON, schema TBC.
//         - The device creation is controlled in the Edge Driver where a device can be 
//           added, updated and deleted.
//         - The smartthings edge driver will create Child DH's. The name will sync with 
//           the name of the device created in Smartthings_arduino.
//         - Device details are stored in EEPROM, so rebooting brings the data back.
//         - Flexibility in allowing multiple devices with the same or different device type
//         - Mulitple smartthings_arduino can exist, and is managed by the edge driver, of
//           which each has there own unique mac address, ip address, mDNS name, device_name
//  TODO:
//      Write to eeprom
//      Delete a device
//      A sync routine - who is the master of who, but having the smartthings tell the driver
//                       what is a child device, and if it does not align delete it from eeprom
//                       with delete, but also on init check for this. Do a list of devices, check it exists
//      How to take features away when not needed, ie a siren without a flasher for alarm
//      Build a reset routine by a pin reset, make use of the LED 13 to give good indications of what is happening
//******************************************************************************************
#include <SPI.h>
#include <Ethernet.h>
#include <ArduinoJson.h>
#include <EEPROM.h>
#include <EthernetUdp.h>
#include <ArduinoMDNS.h>
// Driver for temperature / humidity sensors
#include <AM2302-Sensor.h>
// Diriver for light sensors
#include <Wire.h>
#include <BH1750.h>

// Replace with your network settings
byte mac[6];                     // MAC address is generated randomly and saved
// IPAddress ip(192, 168, 10, 36);  // IP address of the Arduino, blank out to use DNS
IPAddress ip(0,0,0,0);  // IP address of the Arduino, blank out to use DNS
EthernetServer server(8090);     // Port to listen on
byte gateway[] = { 192, 168, 10, 250 };
byte subnet[] = { 255, 255, 255, 0 };
String mDNSname;

// Assign the lightMeter variable (1 only per device)
BH1750 bh1750;

// Maximum allowed temp/hum sensors of 4 per arduino, but feel free to add more if required, pin set to -1
AM2302::AM2302_Sensor sensor_arr[4] = {
  AM2302::AM2302_Sensor{-1},
  AM2302::AM2302_Sensor{-1},
  AM2302::AM2302_Sensor{-1},
  AM2302::AM2302_Sensor{-1}
};
int sensorPin[4] = {-1,-1,-1,-1};

const int clientLimit = 8;

EthernetClient clients[clientLimit];

int period = 100; // 1/10th of a Second


// Device Config Structure
//
// type: Type of device for this record, see deviceNames structure
// Pin1: Driver pin1 for either input/output digital/analogue
// Pin2: When needed by the driver as Pin1
// StartingState: How you want the driver to start
// invertLogic: General invert the logic of the input/output from HIGH/LOW to LOW/HIGH
// onTime: Amount of time to have the device on, or for it to reset for a sensor
// offTime: Amount of time to have the device off (flasher)
// NoCycles: Amount of time to repeat the flasher, 0 is continuous
struct device {
  uint8_t type;
  uint8_t pin1;
  uint8_t pin2;
  bool startingState;
  bool invertLogic;
  unsigned int onTime;
  unsigned int offTime;
  uint8_t noCycles;
};

// Structure variable used to hold state for devices
//
// Millis will allow for on off timers
// State is to allow for driver state (on/off, for either input/output)
// Instruction is a 16 bit instruction, could be a counter or current instructions
// amount can be used for analogue readings or a counter
struct deviceControl {
  unsigned int instruction;
  long millis;
  boolean state;
  int amount;
};

// Based on the number of bytes you can store in the EEPROM adjust accordingly
const byte noDevices = 100;
byte usedDevices = 0;
struct device deviceNo[noDevices];
struct deviceControl deviceControlNo[noDevices];

// Device drivers call functions (refer to devices.ino)
typedef int (*GeneralFunction) (device &, deviceControl &, String command, int deviceId);
int dev_unassigned(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_dummy(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_water(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_illuminance(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_tempHumid(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_smoke(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_motion(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_contact(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_doorControl(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_button(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_carbonMonoxide(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_switch(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_alarm(device & device, deviceControl & deviceControl, String command, int deviceId);
int dev_dimmerSwitch(device & device, deviceControl & deviceControl, String command, int deviceId);


// Device Type
struct deviceName {
  uint8_t id;
  String name;
  GeneralFunction function;
};

// Define the devices
// capabilities.thermostatMode.thermostatMode.cool({data={supportedThermostatModes={ "off", "auto", "heat", "cool" }, visibility = { displayed = false }}}))
struct deviceName deviceNames[13] = {
    { 0, "Unassigned", dev_unassigned},
    { 1, "Water", dev_water},
    { 2, "Illuminance", dev_illuminance},
    { 3, "TempHumid", dev_tempHumid},
    { 4, "Smoke", dev_smoke},
    { 5, "Motion", dev_motion},
    { 6, "Contact", dev_contact},
    { 7, "DoorControl", dev_doorControl},
    { 8, "Button", dev_button},
    { 9, "CarbonMonoxide", dev_carbonMonoxide},
    { 10, "Switch", dev_switch},
    { 11, "Alarm", dev_alarm},
    { 12, "DimmerSwitch", dev_dimmerSwitch}
};

// Headers required to have functions work
void returnResults(EthernetClient clients[], int code, const JsonDocument& response);
void returnResults(EthernetClient client, int code, const JsonDocument& response);

// Setup Variables
EthernetUDP udp;
MDNS mdns(udp);

// Setup
void setup() {
  Serial.begin(115200);

  // Initialize the I2C bus (BH1750 library doesn't do this automatically)
  Wire.begin();

  // Bootup now
  Serial.println(F("Booting..."));
  display_freeram();

  Serial.println(F("Reserved pin 12 for reset and 13 for led indicator"));
  pinMode(12, INPUT_PULLUP);
  pinMode(13, OUTPUT);
  //digitalWrite(13,HIGH);
 /* 
  if (digitalRead(12) == LOW)
  {
    resetEEPROM();
  }
*/
// Need to fix this with a reset of EEPROM
//  usedDevices = EEPROM.read(7);
  getEEPROM();
  // Load in saved devices
  EEPROM.get(20, deviceNo);
  Serial.println(String("EEPROM Memory usage: ") + (sizeof(deviceNo) + 20) + String(" Bytes"));
  // Need a startup routine to set everything up
  for (int i = 0; i < noDevices; i++)
  {
    if (deviceNo[i].type != 0 and deviceNo[i].type != 255)
    {
      usedDevices = i+1;
      deviceNames[deviceNo[i].type].function(deviceNo[i], deviceControlNo[i], "setup", i);
    }
//usedDevices = 0;/
//noDevices
  }
//  deviceNames[deviceNo[deviceId].type].function(deviceNo[deviceId], deviceControlNo[deviceId], "setup", deviceId);

  // disable SD SPI
  digitalWrite(4, HIGH);

  // disable w5100 SPI
  // digitalWrite(10,HIGH);

  // Small delay to allow for Ethernet setup
  delay(1000);

  // Start Ethernet connection
  // Ethernet.begin(mac, ip, gateway, subnet);
  Ethernet.begin(mac);
  Serial.print(F("Ethernet IP: "));
  Serial.println(Ethernet.localIP());

  // Start server
  server.begin();
  Serial.println(F("TCP server started"));

  // Start mDNS
  mdns.begin(Ethernet.localIP(), mDNSname.c_str());
  Serial.println("mDNS Domain: " + mDNSname + ".local");
  // Small delay between mDNS and register service
  delay(500);

  // Advertise service record
  int result = mdns.addServiceRecord(String(mDNSname + "._arduino").c_str(),
                                     8090,
                                     MDNSServiceTCP);
  // Serial.println(result);
  Serial.println("mDNS server started");

  // ====== test ======
  pinMode(23, INPUT_PULLUP);
 // pinMode(24, OUTPUT);
 
}

void loop() {

  // This actually runs the mDNS module. YOU HAVE TO CALL THIS PERIODICALLY,
  // OR NOTHING WILL WORK! Preferably, call it once per loop().
  mdns.run();

  // check for any new client connecting, and say hello (before any incoming data)
  EthernetClient newClient = server.accept();
  if (newClient) {
    for (byte i = 0; i <= clientLimit; i++) {
      if (i == clientLimit) {
        // Only up to the value of i, otherwise too many open connections, stops blocking on the client end
        // Closed connections are free for future connections
        JsonDocument result;
        result["message"] = F("Exceeded Connections");
        returnResults(newClient, 503, result);
        newClient.stop();
      };
      if (!clients[i]) {
        JsonDocument result;
        result["request"] = F("connection");
        result["message"] = F("New client connection");
        result["clientId"] = i;
//        result["deviceName"] = mDNSname; 
        returnResults(newClient, 200, result);
        // Once we "accept", the client is no longer tracked by EthernetServer
        // so we must store it into our list of clients
        clients[i] = newClient;
        break;
      }
    }
  }

  // check for incoming data from all clients
  for (byte i = 0; i < clientLimit; i++) {
    while (clients[i] && clients[i].available() > 0) {
      // read incoming data from the client
      JsonDocument doc;
      DeserializationError error = deserializeJson(doc, clients[i]);
      if (error) {
        Serial.print(F("deserializeJson() failed: "));
        Serial.println(error.c_str());
        Serial.println(error.code());
        // client.println("Invalid JSON data");
        break;
      }
      // All valid JSON, lets call a parser to find out what is the command
      int result = parseDoc(clients[i], doc);
      if (result > 0)
        usedDevices = result;
      Serial.print("result: ");
      Serial.println(result);
      // TODO: if int false do something, like debug maybe
    }
  }

  // stop any clients which disconnect
  for (byte i = 0; i < clientLimit; i++) {
    if (clients[i] && !clients[i].connected()) {
      clients[i].stop();
    }
  }
  
  // Loop through each device to perform checks and updates
  for (byte i=0; i < usedDevices; i++)
  {
    // If a valid device type then call the device handler function for each cycle
    if (deviceNo[i].type != 0 and deviceNo[i].type != 255)
       deviceNames[deviceNo[i].type].function(deviceNo[i], deviceControlNo[i], "cycle", i);
  }
} // End loop

