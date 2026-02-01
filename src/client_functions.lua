-- Copyright 2022 philh30
--
-- Licensed under the Apache License, Version 2.0 (the "License");
-- you may not use this file except in compliance with the License.
-- You may obtain a copy of the License at
--
--     http://www.apache.org/licenses/LICENSE-2.0
--
-- Unless required by applicable law or agreed to in writing, software
-- distributed under the License is distributed on an "AS IS" BASIS,
-- WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
-- See the License for the specific language governing permissions and
-- limitations under the License.

local capabilities = require("st.capabilities")
local log = require("log")
local socket = require("cosock.socket")
local utils = require "st.utils"
local net_utils = require "st.net_utils"
local mdns = require "st.mdns"
local json = require("st.json")
local discovery = require "discovery"
--local disco = require("disco")
--local config = require("config")
--local eiscp_map = require("eiscp_map")
local info = capabilities["partyvoice23922.infotable"]
local arddevice = capabilities["wanderdream36822.deviceSetCommandV1"]
local buffer = ""

local client_functions = {}

-- Parse incoming to find JSON message
--
function client_functions.msghandler(driver, sock)
    log.debug(string.format('%s Handling a SOCKET msg',sock.device_network_id))

    -- As this function does not provide the parent device, we need to figure it out
    local device_list = driver:get_devices()
    local device
    for _, dev in pairs(device_list) do
        if (dev.network_type == "DEVICE_LAN") then
            if dev.device_network_id == sock.device_network_id then
              device = dev
            end
        end
    end

    -- Read the socket and looking for a CR (*l). If CR then value is in chunk otherwise it is in partial
    -- A complete JSON msg may appear in multiple calls
    local chunk, err, partial = sock:receive("*l")

    if err == "closed" then
        log.debug(utils.stringify_table(sock))
        device:emit_event(capabilities.presenceSensor.presence.not_present())
        device:emit_event(info.info({value = "Disconnected"}))
        return
    end

    -- Sometimes a packet can have string sent twice (in the one packet), this will depulicate the string
    if chunk then
        chunk = client_functions.dedupe_exact_double(chunk)
    end
    if partial then
        partial = client_functions.dedupe_exact_double(partial)
    end

    -- append the chunk and partial
    local data = chunk or partial
    buffer = buffer .. data

    -- If we see a chunk value it is a CR, so process the buffer
    if chunk then
    --    local eol = buffer:find("\n")
   --     if not eol then break end
        log.debug("Buffer is:")
        log.debug(buffer)
        client_functions.process_json(buffer, device)
        buffer = ""
    end

end

function client_functions.dedupe_exact_double(s)
    local len = #s

    -- Must be even length to be an exact double
    if len % 2 ~= 0 then
        return s
    end

    local half = len / 2
    local first = s:sub(1, half)
    local second = s:sub(half + 1)

    if first == second then
        return first
    end

    return s
end

function client_functions.process_json(buffer, device)
    -- Error handling using pcall to trap any errors
    --local jsonerr, jsonres = pcall(json.decode, recvres)
    local jsonerr, jsonres = pcall(json.decode, buffer)
    -- Error == true, okay == false
    if not jsonerr then
        log.error("Error decoding received buffer")
          return
    end
    log.debug(utils.stringify_table(jsonres))
    log.debug(jsonres.code)

    -- Manage any errors (other than 200 as okay)
    if (jsonres.code ~= 200) then
        log.error("Invalid msg")
        -- Add error to msg driver
        device:emit_event(info.info({value = "Disconnected"}))
    end
    log.debug(jsonres.response.request)

    -- Create new device
    if (jsonres.response.request == "add") then
        log.debug("Create new device")
        -- Get from parameter the device type to create
        local ardev = device:get_latest_state("main", arddevice.ID, arddevice.deviceSetCommand.NAME)
        discovery.create_child_device(driver, device, ardev, jsonres.response.deviceId)
    end

    if (jsonres.response.request == "update") then
        log.info("---- Update ----")
        log.info(utils.stringify_table(jsonres.response))
    end

    -- Command handler
    if (jsonres.response.request == "command") then
        local childdev = device:get_child_by_parent_assigned_key(jsonres.response.deviceName)

        if (jsonres.response.deviceType == 'Water') then
            log.debug(jsonres.response.state)
            if (jsonres.response.state == "dry") then
                childdev:emit_event(capabilities.waterSensor.water.dry())
            elseif (jsonres.response.state == "wet") then
                childdev:emit_event(capabilities.waterSensor.water.wet())
            end
        end

        if (jsonres.response.deviceType == 'Illuminance') then
            if (jsonres.response.state == "lux") then
                childdev:emit_event(capabilities.illuminanceMeasurement.illuminance(jsonres.response.value))
            end
        end

        if (jsonres.response.deviceType == 'TempHumid') then
            if (jsonres.response.state == "temperature") then
                childdev:emit_event(capabilities.temperatureMeasurement.temperature({value = jsonres.response.value, unit = "C" }))

            elseif (jsonres.response.state == "humidity") then
                childdev:emit_event(capabilities.relativeHumidityMeasurement.humidity(jsonres.response.value))
            end
        end

        if (jsonres.response.deviceType == 'Smoke') then
            if (jsonres.response.state == "clear") then
                childdev:emit_event(capabilities.smokeDetector.smoke.clear())
            elseif (jsonres.response.state == "detected") then
                childdev:emit_event(capabilities.smokeDetector.smoke.detected())
            elseif (jsonres.response.state == "tested") then
                childdev:emit_event(capabilities.smokeDetector.smoke.tested())
            end
        end

        if (jsonres.response.deviceType == 'Motion') then
            if (jsonres.response.state == "inactive") then
                device:emit_event(capabilities.motionSensor.motion.inactive())
            elseif (jsonres.response.state == "active") then
                device:emit_event(capabilities.motionSensor.motion.active())
            end
        end

        if (jsonres.response.deviceType == 'Contact') then
            if (jsonres.response.state == "open") then
                childdev:emit_event(capabilities.contactSensor.contact.open())
            elseif (jsonres.response.state == "closed") then
                childdev:emit_event(capabilities.contactSensor.contact.closed())
            end
        end

        if (jsonres.response.deviceType == 'DoorControl') then
            if (jsonres.response.state == "closed") then
                childdev:emit_event(capabilities.doorControl.door.closed())
            elseif (jsonres.response.state == "closing") then
                childdev:emit_event(capabilities.doorControl.door.closed())
            elseif(jsonres.response.state == "open") then
                childdev:emit_event(capabilities.doorControl.door.open())
            elseif(jsonres.response.state == "opening") then
                childdev:emit_event(capabilities.doorControl.door.open())
            end
        end

        if (jsonres.response.deviceType == 'Button') then
            if (jsonres.response.state == "pushed") then
                childdev:emit_event(capabilities.button.button.pushed({ state_change = true }))
            elseif (jsonres.response.state == "held") then
                childdev:emit_event(capabilities.button.button.held({ state_change = true }))
            elseif (jsonres.response.state == "double") then
                childdev:emit_event(capabilities.button.button.double({ state_change = true }))
            end
        end

        if (jsonres.response.deviceType == 'CarbonMonoxide') then
            if (jsonres.response.state == "clear") then
                childdev:emit_event(capabilities.carbonMonoxideDetector.carbonMonoxide.clear())
            elseif (jsonres.response.state == "detected") then
                childdev:emit_event(capabilities.carbonMonoxideDetector.carbonMonoxide.detected())
            elseif (jsonres.response.state == "tested") then
                childdev:emit_event(capabilities.carbonMonoxideDetector.carbonMonoxide.tested())
            end
        end

        if (jsonres.response.deviceType == 'Switch') then
            if (jsonres.response.state == "on") then
                childdev:emit_event(capabilities.switch.switch.on())
            elseif (jsonres.response.state == "off") then
                childdev:emit_event(capabilities.switch.switch.off())
            end
        end

        if (jsonres.response.deviceType == 'Alarm') then
            log.debug(jsonres.response.state)
            if (jsonres.response.state == "off") then
                childdev:emit_event(capabilities.alarm.alarm.off())
            elseif (jsonres.response.state == "both") then
                childdev:emit_event(capabilities.alarm.alarm.both())
            elseif (jsonres.response.state == "strobe") then
                childdev:emit_event(capabilities.alarm.alarm.strobe())
            elseif (jsonres.response.state == "siren") then
                childdev:emit_event(capabilities.alarm.alarm.siren())
            end
        end

        if (jsonres.response.deviceType == 'DimmerSwitch') then
            if (jsonres.response.state == "on") then
                childdev:emit_event(capabilities.switch.switch.on())
            elseif (jsonres.response.state == "off") then
                childdev:emit_event(capabilities.switch.switch.off())
            end
            if (jsonres.response.level ~= null) then
                childdev:emit_event(capabilities.switchLevel.level(tonumber(jsonres.response.level)))
            end
        end

    end
end

-- @param driver Driver
-- @param device st.Device
function client_functions.connect(driver, device, ip, port)

    local listen_ip = "0.0.0.0"
    local listen_port = 0

    log.trace(string.format('%s CONNECTING TO %s:%s',device.device_network_id,ip,port))
    local client = assert(socket.tcp(), string.format("Create socket %s",device.device_network_id))
    client:settimeout(2)

    assert(client:bind(listen_ip, listen_port), string.format("Bind socket %s",device.device_network_id))
    local ret, msg = client:connect(ip,port)
    if ret == nil then
        log.error (string.format('%s CONNECTION TO %s:%s FAILED',device.device_network_id,ip,port))
        client:close()
        device:emit_event(capabilities.presenceSensor.presence.not_present())
        device:emit_event(info.info({value = "Connection Failed"}))
        device:offline()
    else
        client:settimeout(0)
        client.device_network_id = device.device_network_id
        DEVICE_MAP[device.device_network_id].status = true
        DEVICE_MAP[device.device_network_id].sock = client
        -- need to also think about unregister - does it support multiple channels ***************
        driver:unregister_channel_handler(client, client_functions.msghandler)
        driver:register_channel_handler(client, client_functions.msghandler, string.format("Socket handler %s",device.device_network_id))
        log.debug(string.format('%s CONNECTED TO %s:%s',device.device_network_id,ip,port))
        device:emit_event(capabilities.presenceSensor.presence.present())
        device:emit_event(info.info({value = "Connected"}))
        device:online()
        DEVICE_MAP[device.device_network_id].sock:send("{'request':'ping'}")
        -- this is to forece a capability, in this case refresh
        -- driver:inject_capability_command(device,{component="main",capability="refresh",command="refresh",args={}})
        return client
    end
end

function client_functions.reset_connection(driver,device)
    DEVICE_MAP[device.device_network_id].sock:close()
    client_functions.connect(driver, device, DEVICE_MAP[device.device_network_id].address, DEVICE_MAP[device.device_network_id].port)
end

function client_functions.setup_connection(driver,device)
    if not DEVICE_MAP[device.device_network_id] then
        DEVICE_MAP[device.device_network_id] = {}
        DEVICE_MAP[device.device_network_id].status = false
    end

    -- Find the IP address for the arduino device
    if not (DEVICE_MAP[device.device_network_id] or {}).sock then
        local discover_responses = mdns.discover("_arduino._tcp", "local") or {}


        for idx, found in ipairs(discover_responses.found) do
            -- sanity check that the answer contains a response to the correct service type,
            -- and we only want to process ipv4
            if found ~= nil and found.service_info.service_type == "_arduino._tcp"
                    and net_utils.validate_ipv4_string(found.host_info.address) then
                -- process response
                local device_network_id = found.service_info.name
                DEVICE_MAP[device_network_id].address = found.host_info.address
                DEVICE_MAP[device_network_id].port = found.host_info.port
            end
        end
    end
end

function client_functions.check_connection(driver,device)
    client_functions.setup_connection(driver,device)

    if ((DEVICE_MAP or {})[device.device_network_id] or {}).address and DEVICE_MAP[device.device_network_id].port then
        client_functions.connect(driver,device,DEVICE_MAP[device.device_network_id].address,DEVICE_MAP[device.device_network_id].port)
    elseif not ((DEVICE_MAP or {})[device.device_network_id] or {}).address then
        log.error(string.format("%s CANNOT CONNECT. CHECK CONNECTION AND REFRESH",device.device_network_id))
        device:emit_event(info.info({value = "Cannot Connect"}))
        device:emit_event(capabilities.presenceSensor.presence.not_present())
        device:offline()
    else
        log.debug(utils.stringify_table(DEVICE_MAP[device.device_network_id].address))
        log.error(string.format("%s CANNOT CONNECT. ADDRESS NOT FOUND",device.device_network_id))
        device:emit_event(info.info({value = "Cannot Connect"}))
        device:emit_event(capabilities.presenceSensor.presence.not_present())
        device:offline()
    end
end

function client_functions.refresh_connection(driver,device)
    log.debug(string.format('%s REFRESH CONNECTION',device.device_network_id))
    local landevice
    if (device.network_type == "DEVICE_LAN") then
        landevice = device
    else
        landevice = device:get_parent_device()
    end
    if (DEVICE_MAP[landevice.device_network_id] or {}).sock then
        log.info(string.format('%s DISCONNECTING - CONNECTION REFRESH',landevice.device_network_id))
        DEVICE_MAP[landevice.device_network_id].sock:close()
        DEVICE_MAP[landevice.device_network_id].sock = nil
    end
    device:emit_event(info.info({value = "Connecting..."}))
    device:emit_event(capabilities.presenceSensor.presence.not_present())
    client_functions.check_connection(driver,landevice)
end

return client_functions
