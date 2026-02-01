local log = require "log"
local capabilities = require "st.capabilities"
local utils = require "st.utils"
local discovery = require "discovery"
local command_handlers = {}
local cosock = require "cosock"
local http = cosock.asyncify "socket.http"
local client_functions = require "client_functions"
local info = capabilities["partyvoice23922.infotable"]
local arddevice = capabilities["wanderdream36822.deviceSetCommandV1"]

function command_handlers.pushfn(driver, device, command)
    log.debug("push")
    local ardev = device:get_latest_state("main", arddevice.ID, arddevice.deviceSetCommand.NAME)
    log.debug(ardev)

    log.debug("{'request':'add', 'data': {'deviceType': '" .. ardev .. "'}}")
    local res = DEVICE_MAP[device.device_network_id].sock:send("{'request':'add', 'data': {'deviceType': '" .. ardev .. "'}}")

    if (ardev == "Switch") then
        log.debug("Got here")
    end
end

function command_handlers.switch(driver, device, command)
    log.debug("Switch")
    local landevice = device:get_parent_device()
    log.debug("{'request':'command', 'deviceName': '" .. device.parent_assigned_child_key .. "', 'command': '" .. command.command ..  "'}")
    log.debug(command.command)
    local res = DEVICE_MAP[landevice.device_network_id].sock:send("{'request':'command', 'deviceName': '" .. device.parent_assigned_child_key .. "', 'command': '" .. command.command ..  "'}")
    log.debug("{'request':'command', 'deviceName': '" .. device.parent_assigned_child_key .. "', 'command': '" .. command.command ..  "'}")
end

function command_handlers.switchLevel(driver, device, command)
    log.debug("SwitchLevel")
    local landevice = device:get_parent_device()
    log.debug("{'request':'command', 'deviceName': '" .. device.parent_assigned_child_key .. "', 'command': 'level', 'level': '" .. command.args.level ..  "'}")
    log.debug(utils.stringify_table(command))
    local res = DEVICE_MAP[landevice.device_network_id].sock:send("{'request':'command', 'deviceName': '" .. device.parent_assigned_child_key .. "', 'command': 'level', 'level': '" .. command.args.level ..  "'}")
    log.debug("Your here")
end

function command_handlers.doorControl(driver, device, command)
    local landevice = device:get_parent_device()
    log.debug("{'request':'command', 'deviceName': '" .. device.parent_assigned_child_key .. "', 'command': '" .. command.command ..  "'}")
    log.debug(command.command)
    local res = DEVICE_MAP[landevice.device_network_id].sock:send("{'request':'command', 'deviceName': '" .. device.parent_assigned_child_key .. "', 'command': '" .. command.command ..  "'}")
end

function command_handlers.alarm(driver, device, command)
    log.debug("Alarm")
    local landevice = device:get_parent_device()
    log.debug("{'request':'command', 'deviceName': '" .. device.parent_assigned_child_key .. "', 'command': '" .. command.command ..  "'}")
    local res = DEVICE_MAP[landevice.device_network_id].sock:send("{'request':'command', 'deviceName': '" .. device.parent_assigned_child_key .. "', 'command': '" .. command.command ..  "'}")
end


function command_handlers.deviceSet(driver, device, command)
    log.debug("Device Set")
    log.debug(utils.stringify_table(command.args.value))
    -- Note args is a structure with a value = "string"
    device:emit_event(arddevice.deviceSetCommand(command.args))

end

function command_handlers.do_refresh(driver,device,command)
    log.info("[" .. device.id .. "] do refresh")
    local landevice
    log.info(device.network_type)
    if (device.network_type == "DEVICE_LAN") then
        landevice = device
    else
        landevice = device:get_parent_device()
    end
    client_functions.refresh_connection(driver, landevice)
    if (DEVICE_MAP[landevice.device_network_id].status == true) then
        device:online()
    else
        device:offline()
    end
    --    device:emit_event_for_endpoint("alarm.v1", capabilities.alarm.alarm.off())
    --   device:emit_event_for_endpoint(command.src_channel, capabilities.alarm.alarm.off())
end


    return command_handlers
