
// Dummy function for new devices, until driver function is written
int dev_dummy(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  Serial.println("Dummy device");
  return(false);
}


// Dummy function for new devices, until driver function is written
int dev_unassigned(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  Serial.println("Device is undefined");
  return(false);
}

// type: water
// Description: Used for water sensors
// pin1: input, low signal sends water alarm
// pin2: Unused
// invertLogic: reverses the off (High) and on (Low) for the sensor input
// NoCycles: Unused
// onTime: Amount of seconds/10 that the alarm stays on after it is low / resets
// offTime: Unused
// startingState: false = INPUT_PULLUP
int dev_water(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    // pin1 - Water sensor detected
    if (digitalRead(device.pin1) ^ device.invertLogic == LOW && deviceControl.state == LOW)
    {
      deviceControl.state = HIGH;
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Water detected");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("wet");
      returnResults(clients, 200, result);
      return(true);
    }
    // Water sensor detected stopped, but set timer before sending off (pin1 & pin2)
    else if (digitalRead(device.pin1) ^ device.invertLogic == HIGH &&
             deviceControl.state == HIGH && deviceControl.instruction == false)
    {
      deviceControl.state = LOW;
      deviceControl.instruction = true;
      deviceControl.millis = millis();
      return(true);
    }

    // If delay finished and smoke is now clear, it could be detected in between so it resets
    // Need to fact it may go off again
    else if (millis()-deviceControl.millis > device.onTime*period && deviceControl.instruction == true)
    {
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Water sensor dry");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("dry");
      returnResults(clients, 200, result);
      return(true);
    }
    return(true); // Nothing to do
  }

  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  if (command == "setup")
  {
    if (device.pin1 > 0)
    {
      if (device.startingState == false)
        pinMode(device.pin1, INPUT_PULLUP);
      else
        pinMode(device.pin1, INPUT);
    }
    deviceControl.state = LOW;
    deviceControl.instruction = false;    
  }
  return(true);
}

// type: dev_illuminance (BH1750FVI GY30)
// Description: Used for illuminance (Light in lux)
// pin1: Address
// pin2: Unused
// invertLogic: Unused
// NoCycles: Unused
// onTime: How often to take a read
// onTime: Unused
// offTime: Unused
// startingState: Unused
int dev_illuminance(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    // Check timeout - update illuminance
    if(millis() - deviceControl.millis >= device.onTime*period  && device.onTime > 0)
    {
      deviceControl.millis = millis(); // Reset millisec to 0
      Serial.println(bh1750.measurementReady());
      float lux = bh1750.readLightLevel();
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Light level change");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("lux");
      result["value"] = lux;
      returnResults(clients, 200, result);
      return(true);
    }
    // pin2 - Tested
    return(true);
  }

  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  //
 TODO: 
  if (command == "setup")
  {
    device.pin1 = 35;
    if (device.pin1 == 35 || device.pin1 == 92)
    {
      Serial.println("Setup BH1750");
      Serial.println(device.pin1);
      // ONE_TIME_LOW_RES_MODE CONTINUOUS_LOW_RES_MODE
      bh1750.begin(BH1750::ONE_TIME_LOW_RES_MODE, device.pin1, &Wire);
    }
  }
  return(true);
}

// type: tempHumid (DHT22)
// Description: Used for temperature & humidity
// pin1: Data Pin
// pin2: Unused
// invertLogic: unused
// NoCycles: Unused
// onTime: How often to take a read
// offTime: Unused
// startingState: Unused
int dev_tempHumid(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    if (device.pin1 == 0 ||    // Need to have pin1 setup (pin2 is not used) 
        device.onTime == 0)  // Need to have onTime
    return(true);

    if(millis() - deviceControl.millis >= device.onTime*period)
    {
      deviceControl.millis = millis(); // Reset millisec to 0
      auto status = sensor_arr[device.noCycles].read();
 //     Serial.print("status of sensor read(): ");
 //     Serial.println(AM2302::AM2302_Sensor::get_sensorState(status));
      if (sensor_arr[device.noCycles].get_Temperature() != -255 && status == AM2302::AM2302_READ_OK)
      {
        JsonDocument result;
        result["request"] = F("command");
        result["message"] = F("Temperature change");
        result["deviceType"] = deviceNames[device.type].name;
        result["deviceId"] = deviceId;
        result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
        result["state"] = F("temperature");
        result["value"] = sensor_arr[device.noCycles].get_Temperature();
        returnResults(clients, 200, result);

        result["message"] = F("Humidity change");
        result["state"] = F("humidity");
        result["value"] = sensor_arr[device.noCycles].get_Humidity();
        returnResults(clients, 200, result);
      }
      return(true);
    }
    return(true);
  }

  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  if (command == "setup")
  {
    if (device.pin1 > 0)
    {
      for (int i=0; i <= 4; i++)
      {
        if (i == 4) return(false);
        if (sensorPin[i] == -1)
        {
          sensorPin[i] = device.pin1;
          device.noCycles = i;
          break; 
        }
      }
//      device.noCycles = 0;
     // Sets the device
      // 0 should be worked out
      sensor_arr[device.noCycles] = AM2302::AM2302_Sensor{device.pin1};
      //sensor_arr[device.noCycles].begin();
      deviceControl.state = LOW;
      deviceControl.instruction = 0;
    }
  }
  return(true);
}

// type: smoke
// Description: Used for smoke alarm
// pin1: input, low signal sends alarm
// pin2: Tested button input (if available)
// invertLogic: reverses the off (High) and on (Low) for the sensor input
// NoCycles: Unused
// onTime: Amount of seconds/10 that the alarm stays on after it is low / resets
// offTime: Unused
// startingState: false = INPUT_PULLUP
int dev_smoke(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    // pin1 - Smoke detected
    if (digitalRead(device.pin1) ^ device.invertLogic == LOW && deviceControl.state == LOW)
    {
      deviceControl.state = HIGH;
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Smoke detected");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("detected");
      returnResults(clients, 200, result);
      return(true);
    }
    // pin2 - Tested
    else if (digitalRead(device.pin2) ^ device.invertLogic == LOW && deviceControl.state == LOW)
    {
      deviceControl.state = HIGH;
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Smoke tested");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("tested");
      returnResults(clients, 200, result);
      return(true);
    }
    // Smoke signal stopped, but set timer before sending off (pin1 & pin2)
    else if (digitalRead(device.pin1) ^ device.invertLogic == HIGH && 
             digitalRead(device.pin2) ^ device.invertLogic == HIGH && 
             deviceControl.state == HIGH && deviceControl.instruction == false)
    {
      Serial.println("You got here");
      deviceControl.state = LOW;
      deviceControl.instruction = true;
      deviceControl.millis = millis();
      return(true);
    }

    // If delay finished and smoke is now clear, it could be detected in between so it resets
    // Need to fact it may go off again
    else if (millis()-deviceControl.millis > device.onTime*period && deviceControl.instruction == true)
    {
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Smoke clear");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("clear");
      returnResults(clients, 200, result);
      return(true);
    }
    return(true); // Nothing to do
  }

  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  // TODO: Send state if pin1 / 2 on
  if (command == "setup")
  {
    if (device.pin1 > 0)
    {
      if (device.startingState == false)
        pinMode(device.pin1, INPUT_PULLUP);
      else
        pinMode(device.pin1, INPUT);
    }
    if (device.pin2 > 0)
    {
      if (device.startingState == false)
        pinMode(device.pin2, INPUT_PULLUP);
      else
        pinMode(device.pin2, INPUT);
    }
    deviceControl.state = LOW;
    deviceControl.instruction = false;
  }
  return(true);
}

// type: motion
// Description: Used for motion detection
// pin1: input, low signal sends motion detected
// pin2: Unused
// invertLogic: reverses the off (High) and on (Low) for the sensor input
// NoCycles: Unused
// onTime: Amount of seconds/10 that the alarm stays on after it is low / resets
// offTime: Unused
// startingState: false = INPUT_PULLUP
int dev_motion(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    // pin1 - Smoke detected
    if (digitalRead(device.pin1) ^ device.invertLogic == LOW && deviceControl.state == LOW)
    {
      deviceControl.state = HIGH;
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Motion active");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("active");
      returnResults(clients, 200, result);
      return(true);
    }
    // Smoke signal stopped, but set timer before sending off (pin1 & pin2)
    else if (digitalRead(device.pin1) ^ device.invertLogic == HIGH && 
             deviceControl.state == HIGH && deviceControl.instruction == false)
    {
      deviceControl.state = LOW;
      deviceControl.instruction = true;
      deviceControl.millis = millis();
      return(true);
    }

    // If delay finished and smoke is now clear, it could be detected in between so it resets
    // Need to fact it may go off again
    else if (millis()-deviceControl.millis > device.onTime*period && deviceControl.instruction == true)
    {
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Motion inactive");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("inactive");
      returnResults(clients, 200, result);
      return(true);
    }
    return(true); // Nothing to do
  }

  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  // TODO: Send state if pin1 / 2 on
  if (command == "setup")
  {
    if (device.pin1 > 0)
    {
      if (device.startingState == false)
        pinMode(device.pin1, INPUT_PULLUP);
      else
        pinMode(device.pin1, INPUT);
    }
    deviceControl.state = LOW;
    deviceControl.instruction = false;
  }
  return(true);
}

// type: contact
// Description: Used for dry contact
// pin1: input, low signal sends contact closed, high signal sends contact open
// pin2: Unused
// invertLogic: reverses the off (High) and on (Low) for the sensor input
// NoCycles: Unused
// onTime: Amount of seconds/10 that the alarm stays on after it is low / resets
// offTime: Unused
// startingState: false = INPUT_PULLUP
int dev_contact(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    // pin1 - Smoke detected
    if (digitalRead(device.pin1) ^ device.invertLogic == LOW && deviceControl.state == LOW)
    {
      deviceControl.state = HIGH;
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Contact closed");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("closed");
      returnResults(clients, 200, result);
      return(true);
    }
    // Contact now open, but set timer before sending off (pin1)
    else if (digitalRead(device.pin1) ^ device.invertLogic == HIGH && 
             deviceControl.state == HIGH && deviceControl.instruction == false)
    {
      deviceControl.state = LOW;
      deviceControl.instruction = true;
      deviceControl.millis = millis();
      return(true);
    }

    // If delay finished and smoke is now clear, it could be detected in between so it resets
    // Need to fact it may go off again
    else if (millis()-deviceControl.millis > device.onTime*period && deviceControl.instruction == true)
    {
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Contact open");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("open");
      returnResults(clients, 200, result);
      return(true);
    }
    return(true); // Nothing to do
  }

  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  // TODO: Send state if pin1 / 2 on
  if (command == "setup")
  {
    if (device.pin1 > 0)
    {
      if (device.startingState == false)
        pinMode(device.pin1, INPUT_PULLUP);
      else
        pinMode(device.pin1, INPUT);
    }
    deviceControl.state = LOW;
    deviceControl.instruction = false;
  }
  return(true);
}

// type: doorControl
// Description: Used for door with sensor on open/closed (ie roller door)
// pin1: output pin / pulse / push button
// pin2: Input sensor open (high) / close (low)
// invertLogic: not reverses the on (High) and off (Low) for the door open/close sensor
// NoCycles: Unused
// onTime: Amount of seconds/10 that the door pulses (push button) is on, 0 equals will stay on indefinitely
// offTime: ? Maybe Calculated time for door to open/close and allow a percentage
// startingState: false = INPUT_PULLUP and true = INPUT for door open/close sensor
// TODO: Need to build reverse logic
int dev_doorControl(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    // Check door state
    // Door open -- device.invertLogic
    if (digitalRead(device.pin2) ^ device.startingState == HIGH && deviceControl.state == LOW)
    {
      deviceControl.state = HIGH;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Door is open");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("open");
      returnResults(clients, 200, result);
      return(true);
    }
    // Door closed
    else if (digitalRead(device.pin2) ^ device.startingState == LOW && deviceControl.state == HIGH)
    {
      deviceControl.state = LOW;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Door is closed");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("closed");
      returnResults(clients, 200, result);
      return(true);
    }

    if (device.pin1 == 0 || device.pin2 == 0 || // Need to have pin1/2 setup 
        device.onTime == 0)
      return(true);
    //
    // offtime for a % of shutting (offtime = time to shut/open)
    //
    if (millis()-deviceControl.millis > device.onTime*period)
    {
      digitalWrite(device.pin1, LOW ^ device.invertLogic);
      deviceControl.millis = millis();
    }
    return(true);
  }
  if (command == "state")
  {
    JsonDocument result;
    result["request"] = "command";
    if (digitalRead(device.pin2) ^ device.startingState == HIGH)
    {
      result["message"] = F("Door is open");
      result["state"] = F("open");
    } else
    {
      result["message"] = F("Door is closed");
      result["state"] = F("closed");
    }
    result["deviceType"] = deviceNames[device.type].name;
    result["deviceId"] = deviceId;
    result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
    returnResults(clients, 200, result);
    return(true);
  }
  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  if (command == "setup")
  {
    if (device.pin1 > 0)
    {
      pinMode(device.pin1, OUTPUT);
      digitalWrite(device.pin1, LOW ^ device.invertLogic);
      // startingstate hear
      //digitalWrite(device.pin1, device.startingState);
      deviceControl.state = LOW;
    }
    if (device.pin2 > 0)
    {
      // device.startingState use to change between pullup or input only;
      // Invertlogic could be used also, to change high low states for open/close
      if (device.startingState == false)
        pinMode(device.pin2, INPUT_PULLUP);
      else
        pinMode(device.pin2, INPUT);
      deviceControl.state = !digitalRead(device.pin2) ^ device.invertLogic; // Do the opposite to trigger update in cycle
      // Either high or low depending on the expected setup startup state
    }
  }
  // open or close
  else if (command == "open" || command == "close")
  {    
    
    JsonDocument result;
    result["request"] = F("command");
    result["message"] = "Command " + command;
    result["deviceType"] = deviceNames[device.type].name;
    result["deviceId"] = deviceId;
    result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
    result["command"] = command;
    if (command == "open")
      result["state"] = "opening";
    else if (command == "close")
      result["state"] = "closing";
    returnResults(clients, 200, result);

    digitalWrite(device.pin1, HIGH ^ device.invertLogic);
  }  
}

// type: button
// Description: Used for push buttons
// pin1: Button 1
// pin2: Button 2
// invertLogic: reverses the off (High) and on (Low) for the sensor input
// NoCycles: Unused
// onTime: Amount of seconds to register a long push (held)
// offTime: Unused
// startingState: false = INPUT_PULLUP
int dev_button(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    // pin1 - Button pushed
    if (digitalRead(device.pin1) ^ device.invertLogic == LOW && deviceControl.state == LOW)
    {
      // change this to record the time, wait to release and that is the logic, you need to allow for double x X clicks
      deviceControl.state = HIGH;
      // Assume first time if the timer is run out
      if (deviceControl.millis < millis() - device.onTime * period)
      {
        deviceControl.amount = 1;
        deviceControl.millis = millis();
      }
      else
        deviceControl.amount++;
      return(true);
    }

    // pin1 - Button released
    if (digitalRead(device.pin1) ^ device.invertLogic == HIGH && 
        deviceControl.state == HIGH)
    {
      deviceControl.state = LOW;
    }

//    Serial.println(deviceControl.millis);
//    Serial.println(millis() - device.onTime * period);
    // Time expired, check how many pushes and for how long
    if (deviceControl.millis < millis() - device.onTime * period &&
        deviceControl.amount > 0)
    {
      Serial.println(deviceControl.millis);
      Serial.println(millis() - device.onTime * period);

      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Button pushed");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);

      if (digitalRead(device.pin1) ^ device.invertLogic == HIGH &&
          deviceControl.amount == 1)
        result["state"] = F("pushed");
      else if (digitalRead(device.pin1) ^ device.invertLogic == HIGH &&
          deviceControl.amount > 1)
        result["state"] = F("double");
      else if (digitalRead(device.pin1) ^ device.invertLogic == LOW)
        result["state"] = F("held");
      returnResults(clients, 200, result);
      deviceControl.amount = 0;
      return(true);
    }
    return(true); // Nothing to do
  }

  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  if (command == "setup")
  {
    if (device.pin1 > 0)
    {
      if (device.startingState == false)
        pinMode(device.pin1, INPUT_PULLUP);
      else
        pinMode(device.pin1, INPUT);
    }
    if (device.pin2 > 0)
    {
      if (device.startingState == false)
        pinMode(device.pin2, INPUT_PULLUP);
      else
        pinMode(device.pin2, INPUT);
    }
    deviceControl.state = LOW;
    deviceControl.instruction = false;    
  }
  return(true);
}

// type: carbonMonoxide
// Description: Used for CarbonMonoxide sensors
// pin1: input, low signal sends CarbonMonoxide alarm
// pin2: Unused
// invertLogic: reverses the off (High) and on (Low) for the sensor input
// NoCycles: Unused
// onTime: Amount of seconds/10 that the alarm stays on after it is low / resets
// offTime: Unused
// startingState: false = INPUT_PULLUP
int dev_carbonMonoxide(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    // pin1 - Carbon Monoxide detected
    if (digitalRead(device.pin1) ^ device.invertLogic == LOW && deviceControl.state == LOW)
    {
      deviceControl.state = HIGH;
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Carbon Monoxide detected");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("detected");
      returnResults(clients, 200, result);
      return(true);
    }
    // pin2 - Tested
    else if (digitalRead(device.pin2) ^ device.invertLogic == LOW && deviceControl.state == LOW)
    {
      deviceControl.state = HIGH;
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Carbon Monoxide tested");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("tested");
      returnResults(clients, 200, result);
      return(true);
    }
    // Smoke signal stopped, but set timer before sending off (pin1 & pin2)
    else if (digitalRead(device.pin1) ^ device.invertLogic == HIGH && 
             digitalRead(device.pin2) ^ device.invertLogic == HIGH && 
             deviceControl.state == HIGH && deviceControl.instruction == false)
    {
      deviceControl.state = LOW;
      deviceControl.instruction = true;
      deviceControl.millis = millis();
      return(true);
    }

    // If delay finished and smoke is now clear, it could be detected in between so it resets
    // Need to fact it may go off again
    else if (millis()-deviceControl.millis > device.onTime*period && deviceControl.instruction == true)
    {
      deviceControl.instruction = false;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Carbon Monoxide clear");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("clear");
      returnResults(clients, 200, result);
      return(true);
    }
    return(true); // Nothing to do
  }

  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  // TODO: Send state if pin1 / 2 on
  if (command == "setup")
  {
    if (device.pin1 > 0)
    {
      if (device.startingState == false)
        pinMode(device.pin1, INPUT_PULLUP);
      else
        pinMode(device.pin1, INPUT);
    }
    if (device.pin2 > 0)
    {
      if (device.startingState == false)
        pinMode(device.pin2, INPUT_PULLUP);
      else
        pinMode(device.pin2, INPUT);
    }
    deviceControl.state = LOW;
    deviceControl.instruction = false;
  }
  return(true);
}

// type: switch
// Description: Basic on / off switch
// pin1: switch output
// pin2: not used
// invertlogic: reverses the on (High) and off (Low)
// noCycles: Number of times to repeat on/off (when On), 0 equals always on or flashing
// onTime: Amount of seconds/10 that the switch is on, 0 equals not set
// offTime: Amount of seconds/10 that the switch is off, 0 equals not set
// StartingState: The state that starts when the driver is reset
int dev_switch(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    if (deviceControl.state ^ device.invertLogic == LOW || // Only process if on
        device.pin1 == 0 ||    // Need to have pin1 setup (pin2 is not used) 
        device.onTime == 0 ||  // Need to have onTime
        device.offTime == 0 || // Need to have offTime
        (device.noCycles*2-1 <= deviceControl.amount && device.noCycles != 0)) // Repeated for most times
      return(true);
    if (isDivisibleByTwo(deviceControl.amount))
    {
      if (millis()-deviceControl.millis > device.onTime*period)
      {
        digitalWrite(device.pin1, LOW ^ device.invertLogic);
        deviceControl.millis = millis();
        if (device.noCycles == 0)
          deviceControl.amount = 1;
        else
          deviceControl.amount++;
      }
    }
    else if (!isDivisibleByTwo(deviceControl.amount))
    {
      if (millis()-deviceControl.millis > device.offTime*period)
      {
        digitalWrite(device.pin1, HIGH ^ device.invertLogic);
        deviceControl.millis = millis();
        if (device.noCycles == 0)
          deviceControl.amount = 0;
        else
          deviceControl.amount++;

      }
    }
    return(true);
  }
  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  if (command == "setup")
  {
    if (device.pin1 > 0)
    {
      pinMode(device.pin1, OUTPUT);
      // Either high or low depending on the expected setup startup state
      digitalWrite(device.pin1, device.startingState ^ device.invertLogic);
      deviceControl.state = device.startingState;
    }
  }
  else if (command == "on")
  {
    if (device.pin1 > 0)
      digitalWrite(device.pin1, HIGH ^ device.invertLogic);
    deviceControl.state = HIGH;
    deviceControl.amount = 0;
    JsonDocument result;
    result["request"] = F("command");
    result["message"] = F("Switch on");
    result["deviceType"] = deviceNames[device.type].name;
    result["deviceId"] = deviceId;
    result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
    result["state"] = F("on");
    returnResults(clients, 200, result);
  }
  else if (command == "off")
  {
    if (device.pin1 > 0)
      digitalWrite(device.pin1, LOW ^ device.invertLogic);
    deviceControl.state = LOW;
    JsonDocument result;
    result["request"] = F("command");
    result["message"] = F("Switch off");
    result["deviceType"] = deviceNames[device.type].name;
    result["deviceId"] = deviceId;
    result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
    result["state"] = F("off");
    returnResults(clients, 200, result);
  }
  return(true);
}

// type: alarm
// Description: Alarm with both strobe and siren
// pin1: Strobe
// pin2: Siren
// invertLogic: reverses the on (High) and off (Low) (For both)
// NoCycles: Number of times to repeat on/off (when On), 0 equals never
// onTime: Amount of seconds/10 that the alarm is on, 0 stays on (Strobe remains on)
// offTime: Amount of seconds/10 that the alarm is off, 0 equals not set
// StartingState: The state that starts when the driver is reset 
int dev_alarm(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    if (deviceControl.state ^ device.invertLogic == LOW || // Only process if on
        device.pin1 == 0 || device.pin2 == 0 || // Need to have pin1/2 setup 
        device.onTime == 0 || // Nothing to process if no onTime
        device.offTime == 0 || // Nothing to process of no offTime 
        (device.noCycles*2-1 <= deviceControl.amount && device.noCycles != 0)) // Maximum no cycles reached, have to wait for reset off/on
      return(true);
    if (isDivisibleByTwo(deviceControl.amount))
    {
      if (millis()-deviceControl.millis > device.onTime*period)
      {
       digitalWrite(device.pin2, LOW ^ device.invertLogic);
        deviceControl.millis = millis();
        if (device.noCycles == 0)
          deviceControl.amount = 1;
        else
          deviceControl.amount++;
      }
    }
    else if (!isDivisibleByTwo(deviceControl.amount))
    {
      if (millis()-deviceControl.millis > device.offTime*period)
      {
        digitalWrite(device.pin2, HIGH ^ device.invertLogic);
        deviceControl.millis = millis();
        if (device.noCycles == 0)
          deviceControl.amount = 0;
        else
          deviceControl.amount++;
      }
    }
    return(true);
  }
  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  if (command == "setup")
  {
    deviceControl.instruction = 0b00000000;
    deviceControl.amount = 0;
    if (device.pin1 > 0)
    {
      pinMode(device.pin1, OUTPUT);
      // Either high or low depending on the expected setup startup state
      digitalWrite(device.pin1, device.startingState ^ device.invertLogic);
      deviceControl.state = device.startingState;
      deviceControl.instruction = deviceControl.instruction | (0b00000001 * device.startingState); // Bit 1 is flasher if startingState = True (on)
    }
    if (device.pin2 > 0)
    {
      pinMode(device.pin2, OUTPUT);
      // Either high or low depending on the expected setup startup state
      digitalWrite(device.pin2, device.startingState ^ device.invertLogic);
      deviceControl.state = device.startingState;
      deviceControl.instruction = deviceControl.instruction | (0b00000010 * device.startingState); // Bit 2 is siren if startingState = True (on)
    }
  }
  else if (command == "both")
    {
      digitalWrite(device.pin1, HIGH ^ device.invertLogic);
      digitalWrite(device.pin2, HIGH ^ device.invertLogic);
      deviceControl.state = true;
      deviceControl.instruction = deviceControl.instruction & 0b11111111; // Bit 1/2 is strobe/siren True (on)
      deviceControl.amount = 0;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Flash and Siren");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("both");
      returnResults(clients, 200, result);
  }
  else if (command == "off")
  {
      digitalWrite(device.pin1, LOW ^ device.invertLogic);
      digitalWrite(device.pin2, LOW ^ device.invertLogic);
      deviceControl.state = false;
      deviceControl.instruction = deviceControl.instruction & 0b11111100; // Bit 1/2 is strobe/siren False (off)
      deviceControl.amount = 0;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Off");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("off");
      returnResults(clients, 200, result);
  }
  else if (command == "strobe")
  {
      digitalWrite(device.pin1, HIGH ^ device.invertLogic);
      digitalWrite(device.pin2, LOW ^ device.invertLogic);
      deviceControl.state = true;
      deviceControl.instruction = deviceControl.instruction & 0b11111101; // Bit 1 is strobe false (on)
      deviceControl.amount = 0;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Flash only");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("strobe");
      returnResults(clients, 200, result);
  }
  else if (command == "siren")
  {
      digitalWrite(device.pin1, LOW ^ device.invertLogic);
      digitalWrite(device.pin2, HIGH ^ device.invertLogic);
      deviceControl.state = true;
      deviceControl.instruction = deviceControl.instruction & 0b11111110; // Bit 2 is siren false (on)
      deviceControl.amount = 0;
      JsonDocument result;
      result["request"] = F("command");
      result["message"] = F("Siren only");
      result["deviceType"] = deviceNames[device.type].name;
      result["deviceId"] = deviceId;
      result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
      result["state"] = F("siren");
      returnResults(clients, 200, result);
  }
  return(true);
}

// type: dimmerSwitch
// Description: Basic on / off switch
// pin1: switch output
// pin2: not used
// invertlogic: reverses the on (High) and off (Low)
// noCycles: Number of times to repeat on/off (when On), 0 equals always on or flashing
// onTime: Amount of seconds/10 that the switch is on, 0 equals not set
// offTime: Amount of seconds/10 that the switch is off, 0 equals not set
// StartingState: The state that starts when the driver is reset
int dev_dimmerSwitch(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  // Normal cycle put here first
  if (command == "cycle")
  {
    if (deviceControl.state ^ device.invertLogic == LOW || // Only process if on
        device.pin1 == 0 ||    // Need to have pin1 setup (pin2 is not used) 
        device.onTime == 0 ||  // Need to have onTime
        device.offTime == 0 || // Need to have offTime
        (device.noCycles*2-1 <= deviceControl.amount && device.noCycles != 0)) // Repeated for most times
      return(true);
    if (isDivisibleByTwo(deviceControl.amount))
    {
      if (millis()-deviceControl.millis > device.onTime*period)
      {
        digitalWrite(device.pin1, LOW);
        deviceControl.millis = millis();
        if (device.noCycles == 0)
          deviceControl.amount = 1;
        else
          deviceControl.amount++;
      }
    }
    else if (!isDivisibleByTwo(deviceControl.amount))
    {
      if (millis()-deviceControl.millis > device.offTime*period)
      {
        analogWrite(device.pin1, deviceControl.instruction);
     //   digitalWrite(device.pin1, HIGH ^ device.invertLogic);
        deviceControl.millis = millis();
        if (device.noCycles == 0)
          deviceControl.amount = 0;
        else
          deviceControl.amount++;

      }
    }
    return(true);
  }
  // Initialise parameters for all other commands
  deviceControl.millis = millis(); // Reset millisec to 0
  deviceControl.amount = 0; // Reset back to 0, for NoCycles, on/off times
  // Setup the device
  if (command == "setup")
  {
    deviceControl.amount = 0;
    deviceControl.instruction = 100;
    if (device.pin1 > 0)
    {
      pinMode(device.pin1, OUTPUT);
      // Either high or low depending on the expected setup startup state
      analogWrite(device.pin1, deviceControl.instruction);
    }
    else if (device.pin2 > 0)
    {
      pinMode(device.pin2, OUTPUT);
      // Either high or low depending on the expected setup startup state
      digitalWrite(device.pin2, device.startingState ^ device.invertLogic);
      deviceControl.state = device.startingState;
    }
  }
  else if (command == "on")
  {
    if (device.pin1 > 0)
      analogWrite(device.pin1, deviceControl.instruction);
    if (device.pin2 > 0)
      digitalWrite(device.pin2, HIGH ^ device.invertLogic);
    deviceControl.state = HIGH;
    deviceControl.amount = 0;
    JsonDocument result;
    result["request"] = F("command");
    result["message"] = F("Switch on");
    result["deviceType"] = deviceNames[device.type].name;
    result["deviceId"] = deviceId;
    result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
    result["state"] = F("on");
    result["level"] = deviceControl.instruction;
    returnResults(clients, 200, result);
  }
  else if (command == "off")
  {
    if (device.pin1 > 0)
      digitalWrite(device.pin1, LOW ^ device.invertLogic);
    if (device.pin2 > 0)
      digitalWrite(device.pin2, LOW ^ device.invertLogic);
    deviceControl.state = LOW;
    JsonDocument result;
    result["request"] = F("command");
    result["message"] = F("Switch off");
    result["deviceType"] = deviceNames[device.type].name;
    result["deviceId"] = deviceId;
    result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
    result["state"] = F("off");
    result["level"] = deviceControl.instruction;
    returnResults(clients, 200, result);
  }
  else if (command == "level")
  {
    if (device.pin1 > 0)
      analogWrite(device.pin1, floor(deviceControl.instruction*255/100));
    deviceControl.state = HIGH;
    deviceControl.amount = 0;
    JsonDocument result;
    result["request"] = F("command");
    result["message"] = F("Level set");
    result["deviceType"] = deviceNames[device.type].name;
    result["deviceId"] = deviceId;
    result["deviceName"] = getDeviceName(deviceNo[deviceId], deviceId);
    result["state"] = F("level");
    result["level"] = deviceControl.instruction;
    returnResults(clients, 200, result);
  }
  return(true);
}

// Call back function because
int callDevice(device & device, deviceControl & deviceControl, String command, int deviceId)
{
  deviceNames[device.type].function(device, deviceControl, command, deviceId);
  return(true); //
}