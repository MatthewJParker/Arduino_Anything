-- require st provided libraries
local capabilities = require "st.capabilities"
local Driver = require "st.driver"
local log = require "log"
local utils = require "st.utils"
local net_utils = require "st.net_utils"
local mdns = require "st.mdns"
local json = require("st.json")

-- require custom handlers from driver package
local command_handlers = require "command_handlers"
local client_functions = require "client_functions"
local discovery = require "discovery"

local info = capabilities["partyvoice23922.infotable"]
local arddevice = capabilities["wanderdream36822.deviceSetCommandV1"]

DEVICE_MAP = {}

-----------------------------------------------------------------
-- local functions
-----------------------------------------------------------------
-- this is called to check the connection is still alive
local function keep_alive(driver,device)
  local function poll()
      log.debug(string.format('%s POLLING TO KEEP CONNECTION ALIVE',device.device_network_id))
      client_functions.check_connection(driver,device)
  --    refresh_handler(driver,device) - Code to resend a command to the network port
  end
  if not (DEVICE_MAP[device.device_network_id] or {}).alive then
    if not DEVICE_MAP[device.device_network_id] then DEVICE_MAP[device.device_network_id] = {} end
    DEVICE_MAP[device.device_network_id].alive = device.thread:call_on_schedule(30*60, poll) -- 30*60 Query power every 30 minutes
    DEVICE_MAP[device.device_network_id].sock:send("{'request':'ping'}")
    log.debug("Setup schedule for 30 minutes")
  end
end

local function wait_for_response(driver,device,component,capability,attribute)
  local function do_reconnect()
    log.warn(string.format('%s CONNECTION DROPPED',device.device_network_id))
    device.thread:cancel_timer(DEVICE_MAP[device.device_network_id].response)
    DEVICE_MAP[device.device_network_id].response = nil
    client_functions.refresh_connection(driver, device)
  end
  local function do_query()
    log.warn(string.format('%s NO RESPONSE - QUERYING %s:%s:%s',device.device_network_id,component,capability,attribute))
    local msg = "{}"
    if msg and DEVICE_MAP[device.device_network_id].sock then DEVICE_MAP[device.device_network_id].sock:send(msg) end
    device.thread:cancel_timer(DEVICE_MAP[device.device_network_id].response)
    DEVICE_MAP[device.device_network_id].response = device.thread:call_with_delay(4, do_reconnect)
  end
  if not DEVICE_MAP[device.device_network_id].response then
    DEVICE_MAP[device.device_network_id].response = device.thread:call_with_delay(1, do_query)
  end
end

-- this is called once a device is added by the cloud and synchronized down to the hub
local function device_added(driver, device)
  log.info("[" .. device.id .. "] Adding new Arduino Anything device")
  log.debug("................................................................")
 -- local childDev = device:get_child_by_parent_assigned_key("alarm.v2")
  if (device.network_type == "DEVICE_EDGE_CHILD") then
    log.debug(device.parent_assigned_child_key)
    -- Key logic here
  end
--  execution_environment="HUBCORE",
--  id="a0ba8311-775a-47a5-b367-2c0e0df09ed7",
--  label="Arduino Alarm",
--  network_type="DEVICE_EDGE_CHILD",
--  parent_assigned_child_key="alarm.v2", -- This can be really helpful for device specific commands
--  parent_device_id="1dedea91-61a6-4236-bb99-0674412cfa34",
--  preferences={invertLogic=false, noCycles=0, offTime=0, onTime=0, pin1=0, pin2=0, startingState=false},
--  profile={components={main={capabilities={alarm={id="alarm", version=1}, refresh={id="refresh", version=1}},

  log.debug(device.label)
  if (device.label == "Arduino.Water") then
    device:emit_event(capabilities.waterSensor.water.dry())
  elseif (device.label == "Arduino.Illuminance") then
    device:emit_event(capabilities.illuminanceMeasurement.illuminance(0))
  elseif (device.label == "Arduino.TempHumid") then
    device:emit_event(capabilities.temperatureMeasurement.temperature({value = 0, unit = "C" }));
    device:emit_event(capabilities.relativeHumidityMeasurement.humidity(0));
  elseif (device.label == "Arduino.Smoke") then
    device:emit_event(capabilities.smokeDetector.smoke.clear())
  elseif (device.label == "Arduino.Motion") then
    device:emit_event(capabilities.motionSensor.motion.inactive())
  elseif (device.label == "Arduino.Contact") then
    device:emit_event(capabilities.contactSensor.contact.open())
  elseif (device.label == "Arduino.DoorControl") then
    device:emit_event(capabilities.doorControl.door.closed())
  elseif (device.label == "Arduino.Button") then
    for _, component in pairs(device.profile.components) do
      device:emit_component_event(component,
              capabilities.button.numberOfButtons({ value = 1 }, { visibility = { displayed = false } }))
      device:emit_component_event(component,
              capabilities.button.supportedButtonValues({ "pushed", "held", "double" }, { visibility = { displayed = false } }))
    end
    device:emit_event(capabilities.button.button.pushed({state_change = false}))
  elseif (device.label == "Arduino.CarbonMonoxide") then
    device:emit_event(capabilities.carbonMonoxideDetector.carbonMonoxide.clear())
  elseif (device.label == "Arduino.Switch") then
    device:emit_event(capabilities.switch.switch.off())
  elseif (device.label == "Arduino.Alarm") then
     device:emit_event(capabilities.alarm.alarm.off())
  elseif (device.label == "Arduino.DimmerSwitch") then
    device:emit_event(capabilities.switch.switch.off())
    device:emit_event(capabilities.switchLevel.level(100));
  end
end

-- this is called both when a device is added (but after `added`) and after a hub reboots, or driver updated.
local function device_init(driver, device)

  -- may need to align this function based on the device type, as I think it will call it for each child, but will need to check


  log.info("[" .. device.id .. "] Initializing Arduino Anything device")

  if (device.network_type ~= "DEVICE_LAN") then
    device:online()
    return
  end

  device:emit_event(arddevice.deviceSetCommand({value = "Unassigned"}))
  device:emit_event(capabilities.presenceSensor.presence.not_present())
  device:emit_event(info.info({value = "Connecting..."}))

  -- This will attempt to reconnect based on MDNS call and aligning the driver
  client_functions.check_connection(driver,device)
  -- Remove for now, but a neccessary function for checking network status
  -- keep_alive(driver,device)
end

-- this is called when a device is removed by the cloud and synchronized down to the hub
local function device_removed(driver, device)
  log.info("[" .. device.id .. "] Removing Arduino Anything device")
  if DEVICE_MAP[device.device_network_id] then
    if DEVICE_MAP[device.device_network_id].alive then
      device.thread:cancel_timer(DEVICE_MAP[device.device_network_id].alive)
      DEVICE_MAP[device.device_network_id].alive = nil
    end
    DEVICE_MAP[device.device_network_id].sock:close()
    DEVICE_MAP[device.device_network_id] = nil
  end
end

-- this is called when a device is removed by the cloud and synchronized down to the hub
local function do_configure(driver, device)
  log.info("[" .. device.id .. "] do configure")
end

-- this is called when a device is removed by the cloud and synchronized down to the hub
local function info_changed(driver, device, event,args)
  log.info("[" .. device.id .. "] Info Changed")
  log.info(device.network_type)
-- local Configuration = (require "st.zwave.CommandClass.Configuration")({ version=4 })
-- device:send(Configuration:Set({parameter_number = prefs[id].parameter_numb
--  device:send(Configuration:Set({parameter_number = prefs[id].parameter_number, size = prefs[id].size, configuration_value = new_parameter_value}))
  if (device.network_type == "DEVICE_EDGE_CHILD") then
    local preferences = utils.deep_copy(device.preferences)
--    preferences.deviceType = "DoorControl"  -- Nice but "Not needed"
    preferences.deviceName = device.parent_assigned_child_key
    local enc = json.encode(preferences)
    enc = "{request:'update', data: " .. enc .. "}"
    log.info(enc)
    local landevice = device:get_parent_device()
    if (DEVICE_MAP[landevice.device_network_id].status == true) then
      local res = DEVICE_MAP[landevice.device_network_id].sock:send(enc)
    end
  end
end

-- create the driver object
local arduino_anything_driver = Driver("arduino_anything", {
  discovery = discovery.handle_discovery,
  lifecycle_handlers = {
    added = device_added,
    init = device_init,
    removed = device_removed,
    doConfigure = do_configure,
    infoChanged = info_changed
  },
  capability_handlers = {
    [arddevice.ID] = {
      [arddevice.commands.setdeviceSetCommand.NAME] = command_handlers.deviceSet,
    },
    [capabilities.momentary.ID] = {
      [capabilities.momentary.commands.push.NAME] = command_handlers.pushfn,
    },
    [capabilities.switch.ID] = {
      [capabilities.switch.commands.on.NAME] = command_handlers.switch,
      [capabilities.switch.commands.off.NAME] = command_handlers.switch,
    },
    [capabilities.switchLevel.ID] = {
      [capabilities.switchLevel.commands.setLevel.NAME] = command_handlers.switchLevel,
    },
    [capabilities.alarm.ID] = {
      [capabilities.alarm.commands.both.NAME] = command_handlers.alarm,
      [capabilities.alarm.commands.siren.NAME] = command_handlers.alarm,
      [capabilities.alarm.commands.strobe.NAME] = command_handlers.alarm,
      [capabilities.alarm.commands.off.NAME] = command_handlers.alarm,
    },
    [capabilities.doorControl.ID] = {
      [capabilities.doorControl.commands.close.NAME] = command_handlers.doorControl,
      [capabilities.doorControl.commands.open.NAME] = command_handlers.doorControl,
    },
    [capabilities.refresh.ID] = {
      [capabilities.refresh.commands.refresh.NAME] = command_handlers.do_refresh,
    }
  }
})

-- run the driver
arduino_anything_driver:run()
