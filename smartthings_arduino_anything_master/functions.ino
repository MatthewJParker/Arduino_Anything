void display_freeram() {
  Serial.print(F("SRAM left: "));
  Serial.println(freeRam());
}

int freeRam() {
  extern int __heap_start,*__brkval;
  int v;
  return (int)&v - (__brkval == 0  
    ? (int)&__heap_start : (int) __brkval);  
}

// Split the deviceName that is part of the child device such as in Edge
int getDeviceIdFromName(String deviceName)
{
  // Check first field
  int firstDot = deviceName.indexOf('.');
  if (firstDot == -1 || deviceName.substring(0,firstDot) != mDNSname)
  {
    return(-1);
  }
  // Check for second field
  int secondDot = deviceName.indexOf('.', firstDot+1);
  if (secondDot == -1) // || deviceName.substring(0,firstDot) != mDNSname)
  {
    return(-1);
  }
  // Check it is a valid device type
  int deviceType = getdeviceNameId(deviceName.substring(firstDot+1, secondDot));
  if (deviceType == -1)
  {
    return(-1);
  }
  // Check it is a valid deviceId
  int deviceId = deviceName.substring(secondDot+1).toInt();
  if (String(deviceId) != deviceName.substring(secondDot+1))
  {
    Serial.println("invalid number");
    return(-1);
  }
  // Check device is correct
  if (deviceNo[deviceId].type != deviceType)
  {
    Serial.println("invalid Type");
    return(-1);
  }
  return(deviceId);
}

// Build the deviceName that can be used in the child device such as in Edge
String getDeviceName(struct device device, int deviceNo)
{
  return(mDNSname + "." + deviceNames[device.type].name + "." + deviceNo);
}

// Function to find the device ID from a String passed
int getdeviceNameId(String deviceNameStr)
{
  deviceName device;
  for (deviceName &device : deviceNames)
   {
//      if (device.name.equals(deviceNameStr))
      if (device.name == deviceNameStr)
         return(device.id);
   }
   return(-1);
}

// Find a new device - it cant be more then 255
int findNewDevice()
{
  if (usedDevices == noDevices)
    return(-1);

  for (int i=0; i <= usedDevices; i++)
  {
    if (i >= usedDevices)
        return(i);
    if (deviceNo[i].type == 0 || deviceNo[i].type == 255)
      return(i);
  }

/*  for (int i=0; i <= usedDevices; i++)
  {
    if (deviceNo[i].type == 0 || deviceNo[i].type == 255)
    {
      if (i >= usedDevices)
      {
        if (usedDevices >= noDevices)
           return(-1);
     //    usedDevices++;
      }         
      return(i);
    }
  }*/
  Serial.println("Error");
  return(-1);
}

// Alternative call to send to each client
void returnResults(EthernetClient clients[], int code, const JsonDocument& response)
{
  // Loop through each client connection send a result
  for (byte i = 0; i < clientLimit; i++) 
   {
    //
      if (clients[i].connected())
        returnResults(clients[i], code, response);
   }

}

// Function to return back a response in a structured way
void returnResults(EthernetClient client, int code, const JsonDocument& response)
{
  JsonDocument doc;
  doc["code"] = code;
  doc["device"] = mDNSname; 
  //case on the code send the reason
  switch (code) {
    case 200:
      doc["reason"] = "OK";
      break;
    case 503:
      doc["reason"] = "Service Unavailable";
      break;
    case 422:
      doc["reason"] = "Unprocessable Content";
      break;
    case 401:
      doc["reason"] = "NO Command Provided";
      break;
    default:
      code = 400;
      doc["reason"] = "Bad Request";
      break;        
  }
  doc["code"] = code;
  doc["message"] = String(code) + " " + doc["reason"].as<String>();
  Serial.print(doc["message"].as<String>());
  // If we get a response msg add it to the json
  if (!response.isNull())
  {
    Serial.print(F(" Response: "));
    serializeJson(response, Serial);
    doc["response"] = response;
  }
  Serial.println();
  serializeJson(doc, client);
  client.println();
  
}

void(* resetFunc) (void) = 0;//declare reset function at address 0

// Reset the memory in the EEPROM back to factory reset conditions
void resetEEPROM()
{
   digitalWrite(13,HIGH);
   Serial.println("Reset EEPROM to factory defaults");
   Serial.print("Clearing: ");
   Serial.print(EEPROM.length());
   Serial.println(" bytes");
   for (int i = 0 ; i < EEPROM.length() ; i++) {
      EEPROM.write(i, -1);
   }
   EEPROM.write(7, usedDevices);

   digitalWrite(13,LOW);
   Serial.println("Reset Complete");
}

// Generate a random MAC address so it is unique to the arduino device first load
// But store it away if it is the first MAC address and load from memory
// A check sum is stored to confirm it is a valid MAC address
//void getmac(char* mac2) {
void getEEPROM() {
  // Init vars
  // Use global var:  byte mac[6];
  byte check = 0;
  byte eepromcheck = 0;
  unsigned long localno;

  // Load in EEPROM storage for mac address
  EEPROM.get(0, mac);
  // Get the checksum for the mac address (to ensure it is valid)
  eepromcheck = EEPROM.read(6);
  // Local device no (used for local ping)
  EEPROM.get(8, localno);

  // Generate Checksum to confirm if a valid mac address
  for (int i = 0; i < 6; i++) {
    check ^= mac[i];
  }

  // If no MAC lets create one and store it away for next time
  if (check != eepromcheck || mac[0] == 255) {
    check = 0;
    // Generate a random MAC address
    randomSeed(analogRead(0));  // Seed the random number generator for better randomness
    for (int i = 0; i < 6; i++) {
      mac[i] = random(0, 255);  // Assign a random value to each byte of the MAC address
      if (i == 0) {
        mac[0] &= 0xFE;  // Clear multicast bit
        mac[0] |= 0x02;  // Set local administration bit
      }
      check ^= mac[i];
      //      EEPROM.write(4000+i, mac[i]);
    }
    // Ensure the MAC address is locally administered and unicast
    EEPROM.put(0, mac);
    EEPROM.write(6, check);
    localno = random(1000000, 9999999);
    EEPROM.put(8, localno);
  }

  // Print the MAC Address
  Serial.print(F("MAC Address: "));
  for (int i = 0; i < 6; i++) {
    if (mac[i] < 16)
      Serial.print("0");
    Serial.print(mac[i], HEX);
    if (i < 5)
      Serial.print(F(":"));
  }
  Serial.println();

  // Create a mDNSname to use
  mDNSname = "arduino_" + String(localno);

// Need to add this logic
//  usedDevices = EEPROM.read(7);
//  EEPROM.get(20, deviceNo);

  return;
}

bool isDivisibleByTwo(int num) {
    return num % 2 == 0;
}