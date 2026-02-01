int parseDoc(EthernetClient client, JsonDocument doc)
{
   JsonDocument result;
   if (doc["request"].isNull())
   {
      result["message"] = F("No request provided");
      returnResults(client, 401, result);
   };
   result["request"] = doc["request"];
   int deviceId = -1;
   // Used for code testing on the receiver side, sends a basic command to all clients 
   if (doc["request"] == "ping")
   {
    result["message"] = F("Ping Response");
    returnResults(clients, 200, result);
    return(0);
   }
   else if (doc["request"] == "command")
   {
    // Check if deviceName is sent
    if (!doc["deviceName"].isNull())
    {
      deviceId = getDeviceIdFromName(doc["deviceName"].as<String>());
      if (deviceId == -1)
      {
        result["message"] = F("Not a valid deviceId");
        returnResults(client, 422, result);
        return(-1);
      }
    }
    // Send error no deviceId specified.
    if (doc["deviceId"].isNull() && deviceId == -1)
    {
      result["message"] = F("No deviceId specified");
      returnResults(client, 422, result);
      return(-1);
    }
    // Work out the deviceId if not extracted from the deviceName
    if (deviceId == -1) 
      deviceId = doc["deviceId"].as<int>();
    if (deviceId >= usedDevices)
    {
      result["message"] = F("deviceId is not valid");
      returnResults(client, 422, result);
      return(-1);
    }

    if (doc["command"].isNull())
    {
      // Send error no deviceId specified.
      result["message"] = F("No command provided");
      returnResults(client, 422, result);
      return(-1);
    }

    if (!doc["level"].isNull())
    {
//      deviceControlNo[deviceId].instruction = doc["level"].as<integer>();
      deviceControlNo[deviceId].instruction =  doc["level"].as<unsigned int>();
      Serial.print("Got here");
      Serial.println(deviceControlNo[deviceId].instruction);
    }
    int deviceNameId = deviceNo[deviceId].type;
    deviceNames[deviceNameId].function(deviceNo[deviceId], deviceControlNo[deviceId], doc["command"].as<String>(), deviceId);
    Serial.println(deviceControlNo[deviceId].instruction);
    return(0); 
   }
   // Add a new device
   else if (doc["request"] == "add")
   {

    // lets do this logic for add and update as it is basically the same thing
    int deviceNameId = getdeviceNameId(doc["data"]["deviceType"]);
    if (deviceNameId == -1)
    {
      // Send error cant add more devices thats it.
      result["message"] = F("Invalid sensor name");
      returnResults(client, 422, result);
      return(-1);
    }

    // Find new device and Check we have not exceeded the no of Devices
    int newDeviceId = findNewDevice();
    if (newDeviceId == -1)
    {
      // Send error cant add more devices thats it.
      result["message"] = F("No more devices available");
      returnResults(client, 422, result);            
      return(-1);
    }
     
    // Setup parameters as provided
    if (deviceUpdate(doc, newDeviceId) == false)
    {
      // Send error cant add more devices thats it.
      result["message"] = F("Invalid parameter");
      // If it is the last device free it up (rollback)
//      if (newDeviceId == usedDevices-1)
//        usedDevices--;
      returnResults(client, 422, result);             
      return(-1);
    }

    // Update the deviceNo
    deviceNo[newDeviceId].type = deviceNameId;

    String deviceName = getDeviceName(deviceNo[newDeviceId], newDeviceId);
    // Send to all open clients
    result["message"] = "Adding device " + deviceName;
    result["deviceId"] = newDeviceId;
    result["deviceName"] = deviceName;
    result["deviceType"] = doc["data"]["deviceType"];
    returnResults(clients, 200, result);

    deviceNames[deviceNameId].function(deviceNo[newDeviceId], deviceControlNo[newDeviceId], "setup", newDeviceId);
    Serial.println(deviceNo[newDeviceId].type);
    Serial.println(deviceControlNo[newDeviceId].instruction);
    
    EEPROM.put(20, deviceNo);

    return(newDeviceId+1);
   }
   // Update or delete
   else if (doc["request"] == "update" || doc["request"] == "delete")
   {
    Serial.println("Update/delete command");
    // Get deviceId - Either from deviceName or as a deviceId parameter
    byte deviceId;
    if (doc["data"]["deviceName"].is<String>() == true)
    {
     deviceId = getDeviceIdFromName(doc["data"]["deviceName"].as<String>());
    }
    else if (doc["data"]["deviceId"].is<byte>() != true)
    {
      result["message"] = "deviceId invalid";
      returnResults(client, 422, result);             
      return(-1);
    }
    else deviceId = doc["data"]["deviceId"];

    // Check if deviceId is out of range Second part having the right deviceType could be split
    // || getdeviceNameId(doc["data"]["deviceType"]) != deviceNo[deviceId].type - Took this out for now so it is not mandatory
    if (deviceId >= usedDevices || deviceId >= noDevices )
    {
      result["message"] = "deviceId out of range";
      returnResults(client, 422, result);
      return(-1);
    }
    String deviceName = getDeviceName(deviceNo[deviceId], deviceId);
    if (deviceUpdate(doc, deviceId) == false)
    {
      // Send error cant add more devices thats it.
      result["message"] = F("Invalid parameter");
      returnResults(client, 422, result);             
      return(-1);
    }
    result["message"] = "Device " + doc["request"].as<String>() + "d";
    result["deviceId"] = deviceId;
    result["deviceName"] = deviceName;
    result["deviceType"] = doc["data"]["deviceType"].as<String>();
    result["pin1"] = deviceNo[deviceId].pin1;
    result["pin2"] = deviceNo[deviceId].pin2;
    result["invertLogic"] = deviceNo[deviceId].invertLogic;
    result["onTime"] = deviceNo[deviceId].onTime;
    result["offTime"] = deviceNo[deviceId].offTime;
    result["noCycles"] = deviceNo[deviceId].noCycles;
    returnResults(clients, 200, result);
    deviceNames[deviceNo[deviceId].type].function(deviceNo[deviceId], deviceControlNo[deviceId], "setup", deviceId);
    
    EEPROM.put(20, deviceNo);
    Serial.println("Wrote EEPROM");
    return(0);
   }
   else if (doc["request"] == "list")
   {
    //
    result["message"] = "Device list";
    String deviceName;
    for (byte i=0; i < usedDevices; i++)
    {
      if (deviceNo[i].type != 0)
      {
        deviceName = getDeviceName(deviceNo[i], i);
        result[deviceName]["deviceId"] = i;
        result[deviceName]["pin1"] = deviceNo[i].pin1;
        result[deviceName]["pin2"] = deviceNo[i].pin2;
        result[deviceName]["invertLogic"] = deviceNo[i].invertLogic;
        result[deviceName]["onTime"] = deviceNo[i].onTime;
        result[deviceName]["offTime"] = deviceNo[i].offTime;
        result[deviceName]["noCycles"] = deviceNo[i].noCycles;
      }
    }
    returnResults(clients, 200, result);
    return(0);
   }
   else if (doc["request"] == "reset")
   {
    // {'request':'reset', 'data': {'mDNS': 'arduino_4706692.local'}}
    Serial.println(doc["data"]["mDNS"].as<String>());
    Serial.println(String(mDNSname + ".local"));
    if(doc["data"]["mDNS"].as<String>() == String(mDNSname + ".local"))
    {
      result["message"] = "Resetting arduino anything, you will need to reinstall the device";
      returnResults(client, 422, result);
      Serial.println("A match on MDNS");
      resetEEPROM();
      delay(500);
      resetFunc(); //call reset 
      // resetEEPROM();
    }
    else
    {
      result["message"] = "Invalid mDNS specified, should be: " + String(mDNSname + ".local");
      returnResults(client, 200, result);
      return(-1);
    }
   }
   return(0);

}

// Generic function to update device parameters
bool deviceUpdate(JsonDocument doc, int deviceId)
{
  // Delete command, or add comment set inital values
  if (doc["request"] == "delete" || doc["request"] == "add")
  {
    deviceNo[deviceId].type = 0;
    deviceNo[deviceId].pin1 = 0;
    deviceNo[deviceId].pin2 = 0;
    deviceNo[deviceId].startingState = false;
    deviceNo[deviceId].invertLogic = false;
    deviceNo[deviceId].onTime = 0;
    deviceNo[deviceId].offTime = 0;
    deviceNo[deviceId].noCycles = 0;
  }
  // If delete command your done
  if (doc["request"] == "delete")
    return(true);

  // Setup pin1 if provided
  if (!doc["data"]["pin1"].isNull())
  {
    if (!doc["data"]["pin1"].is<uint8_t>())
    {
      Serial.println(F("Bad pin 1"));
      return(false);
    }
    Serial.println("Setting pin1: " + doc["data"]["pin1"].as<String>());
    deviceNo[deviceId].pin1 = doc["data"]["pin1"].as<uint8_t>();
  }

  // Setup pin2 if provided
  if (!doc["data"]["pin2"].isNull())
  {
    if (!doc["data"]["pin2"].is<uint8_t>())
    {
      Serial.println(F("Bad pin 2"));
      return(false);
    }
    Serial.println("Setting pin2: " + doc["data"]["pin2"].as<String>());
    deviceNo[deviceId].pin2 = doc["data"]["pin2"].as<uint8_t>();
  }

  // Setup Starting State
  if (!doc["data"]["startingState"].isNull())
  {
    if (!doc["data"]["startingState"].is<bool>())
    {
      Serial.println(F("Bad startingState"));
      return(false);
    }
    Serial.println("Setting state: " + doc["data"]["startingState"].as<String>());
    deviceNo[deviceId].startingState = doc["data"]["startingState"].as<bool>();
  }

  // Setup invertLogic state
  if (!doc["data"]["invertLogic"].isNull())
  {
    if (!doc["data"]["invertLogic"].is<bool>())
    {
      Serial.println("Bad invertLogic");
      return(false);
    }
    Serial.println("Setting invertLogic: " + doc["data"]["invertLogic"].as<String>());
    deviceNo[deviceId].invertLogic = doc["data"]["invertLogic"].as<bool>();
  }

  // Setup onTime
  if (!doc["data"]["onTime"].isNull())
  {
    if (!doc["data"]["onTime"].is<int>())
    {
      Serial.println("Bad onTime");
      return(false);
    }
    Serial.println("Setting onTime: " + doc["data"]["onTime"].as<String>()  + " seconds");
    deviceNo[deviceId].onTime = doc["data"]["onTime"].as<int>();
  }

  // Setup offTime
  if (!doc["data"]["offTime"].isNull())
  {
    if (!doc["data"]["offTime"].is<int>())
    {
      Serial.println("Bad offTime");
      return(false);
    }
    Serial.println("Setting offTime: " + doc["data"]["offTime"].as<String>() + " seconds");
    deviceNo[deviceId].offTime = doc["data"]["offTime"].as<int>();
  }

  // Setup noCycles
  if (!doc["data"]["noCycles"].isNull())
  {
    if (!doc["data"]["noCycles"].is<uint8_t>())
    {
      Serial.println("Bad noCycles");
      return(false);
    }
    Serial.println("Setting No Cycles: " + doc["data"]["noCycles"].as<String>());
    deviceNo[deviceId].noCycles = doc["data"]["noCycles"].as<uint8_t>();
  }
  return(true);
}