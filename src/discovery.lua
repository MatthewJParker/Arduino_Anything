local log = require "log"
local utils = require "st.utils"
local net_utils = require "st.net_utils"
local discovery = {}
local mdns = require "st.mdns"

-- handle discovery events, normally you'd try to discover devices on your
-- network in a loop until calling `should_continue()` returns false.
function discovery.handle_discovery(driver, _should_continue)
  log.info("Starting Arduino Discovery")

  local discover_responses = mdns.discover("_arduino._tcp", "local") or {}

  log.info(utils.stringify_table(discover_responses))


  for idx, found in ipairs(discover_responses.found) do
    -- sanity check that the answer contains a response to the correct service type,
    -- and we only want to process ipv4
    if found ~= nil and found.service_info.service_type == "_arduino._tcp"
            and net_utils.validate_ipv4_string(found.host_info.address) then
      -- process response
      log.debug("Found device")
      local device_network_id = found.service_info.name
      log.debug(found.host_info.address)
      log.debug(found.host_info.port)
      log.debug(device_network_id)
      log.debug(utils.stringify_table(found.service_info))
      if not DEVICE_MAP[device_network_id] then
        DEVICE_MAP[device_network_id] = {}
      end
      DEVICE_MAP[device_network_id].address = found.host_info.address
      DEVICE_MAP[device_network_id].port = found.host_info.port

      local metadata = {
        type = "LAN",
        -- the DNI must be unique across your hub, using static ID here so that we
        -- only ever have a single instance of this "device"
        device_network_id = device_network_id,
        label = "Arduino Anything Device",
        profile = "arduino_anything.v1",
        manufacturer = "SmartThings",
        model = "v1",
        vendor_provided_label = nil
      }

      -- tell the cloud to create a new device record, will get synced back down
      -- and `device_added` and `device_init` callbacks will be called
      driver:try_create_device(metadata)
    end
  end
end

function discovery.create_child_device(driver, device, device_type, no)

  local profile = device_type .. ".v1"
  local parent_assigned_child_key = device.device_network_id .. "." .. device_type .. "." .. no

  log.debug(profile)
  log.debug(parent_assigned_child_key)
  local metadata = {
    type = "EDGE_CHILD",
    label = "Arduino." .. device_type,
    profile = profile,
    manufacturer = "SmartThings",
    model = "v1",
    vendor_provided_label = nil,
    parent_device_id = device.id,
    parent_assigned_child_key = parent_assigned_child_key
  }

  -- tell the cloud to create a new device record, will get synced back down
  -- and `device_added` and `device_init` callbacks will be called
   return driver:try_create_device(metadata)
end

return discovery
