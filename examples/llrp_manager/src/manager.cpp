/******************************************************************************
 * Copyright 2020 ETC Inc.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *    http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 ******************************************************************************
 * This file is a part of RDMnet. For more information, go to:
 * https://github.com/ETCLabs/RDMnet
 *****************************************************************************/

#include "manager.h"

#include <cstring>
#include <cstdio>
#include <memory>
#include <stdexcept>

#include "etcpal/cpp/error.h"
#include "etcpal/cpp/inet.h"
#include "etcpal/cpp/uuid.h"
#include "etcpal/cpp/thread.h"
#include "etcpal/cpp/timer.h"
#include "etcpal/netint.h"
#include "etcpal/pack.h"
#include "etcpal/socket.h"
#include "rdmnet/version.h"
#include "rdm/defs.h"

#ifdef _MSC_VER
#pragma warning(disable : 4996)
#endif

bool LlrpManagerExample::Startup(const etcpal::Logger& logger)
{
  printf("ETC Example LLRP Manager version %s initializing...\n", RDMNET_VERSION_STRING);

  auto init_result = rdmnet::Init(logger);
  if (!init_result)
  {
    printf("Failed to initialize the RDMnet library: '%s'\n", init_result.ToCString());
    return false;
  }

  size_t                        num_interfaces = 0u;  // Actual size eventually filled in
  std::vector<EtcPalNetintInfo> netint_list(num_interfaces);
  while (etcpal_netint_get_interfaces(netint_list.data(), &num_interfaces) == kEtcPalErrBufSize)
    netint_list.resize(num_interfaces);

  if (num_interfaces > 0)
  {
    for (const auto& netint : netint_list)
    {
      llrp::Manager manager;
      auto          res = manager.Startup(*this, 0x6574, netint.index, netint.addr.type);
      if (res)
      {
        managers_.insert(std::make_pair(manager.handle(), ManagerInfo{std::move(manager), netint}));
      }
      else
      {
        printf("Warning: couldn't create LLRP Manager on network interface %s (error: '%s').\n",
               etcpal::IpAddr(netint.addr).ToString().c_str(), res.ToCString());
      }
    }

    if (!managers_.empty())
      return true;
  }

  printf("Error: Couldn't set up any network interfaces for LLRP Manager functionality.\n");
  return false;
}

void LlrpManagerExample::Shutdown()
{
  for (auto& manager : managers_)
  {
    manager.second.manager.Shutdown();
  }
  managers_.clear();
  rdmnet::Deinit();
}

LlrpManagerExample::ParseResult LlrpManagerExample::ParseCommandLineArgs(const std::vector<std::string>& args)
{
  auto iter = args.begin();
  if (iter == args.end())
    return ParseResult::kParseErr;  // Nothing in arg list, error
  if (++iter == args.end())
    return ParseResult::kRun;  // No arguments, run the app

  // We have an argument, these are the only valid ones right now.
  if (*iter == "--version" || *iter == "-v")
  {
    return ParseResult::kPrintVersion;
  }
  else if (*iter == "--help" || *iter == "-?" || *iter == "-h")
  {
    return ParseResult::kPrintHelp;
  }
  else
  {
    return ParseResult::kParseErr;
  }
}

void LlrpManagerExample::PrintUsage(const std::string& app_name)
{
  printf("Usage: %s [OPTION]...\n", app_name.c_str());
  printf("With no options, the app will start normally and wait for user input.\n");
  printf("\n");
  printf("Options:\n");
  printf("  --help     Display this help and exit.\n");
  printf("  --version  Output version information and exit.\n");
}

void LlrpManagerExample::PrintVersion()
{
  printf("ETC Example LLRP Manager\n");
  printf("Version %s\n\n", RDMNET_VERSION_STRING);
  printf("%s\n", RDMNET_VERSION_COPYRIGHT);
  printf("License: Apache License v2.0 <http://www.apache.org/licenses/LICENSE-2.0>\n");
  printf("Unless required by applicable law or agreed to in writing, this software is\n");
  printf("provided \"AS IS\", WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express\n");
  printf("or implied.\n");
}

void LlrpManagerExample::PrintCommandList()
{
  printf("LLRP Manager Commands:\n");
  printf("    ?: Print commands\n");
  printf("    d <netint_handle>: Perform LLRP discovery on network interface indicated by\n");
  printf("        netint_handle\n");
  printf("    pt: Print discovered LLRP Targets\n");
  printf("    pi: Print network interfaces\n");
  printf("    i <target_handle>: Get DEVICE_INFO from Target <target_handle>\n");
  printf("    l <target_handle>: Get DEVICE_LABEL from Target <target_handle>\n");
  printf("    gi <target_handle>: Get LIST_INTERFACES from Target <target_handle>\n");
  printf("    gd <target_handle>: Get SEARCH_DOMAIN from Target <target_handle>\n");
  printf("    gfd <target_handle>: Get FACTORY_DEFAULTS state from Target\n");
  printf("        <target_handle>\n");  
  printf("    sf <target_handle>: Set FACTORY_DEFAULTS on Target <target_handle>\n");
  printf("    si <target_handle>: Toggle IDENTIFY_DEVICE on/off on Target <target_handle>\n");
  printf("    sl <target_handle> <label>: Set DEVICE_LABEL to <label> on Target\n");
  printf("        <target_handle>\n");
  printf("    sr <target_handle>: Set RESET_DEVICE on Target <target_handle>\n");
  printf("    sz <target_handle> <interface_id>: Set IPV4_ZEROCONF_MODE\n");
  printf("        with Set INTERFACE_APPLY_CONFIGURATION on Target <target_handle>\n");
  printf("    m <target_handle>: Get MANUFACTURER_LABEL from Target <target_handle>\n");
  printf("    c <target_handle>: Get DEVICE_MODEL_DESCRIPTION from Target <target_handle>\n");
  printf("    s <target_handle> <scope_slot>: Get COMPONENT_SCOPE for Scope Slot\n");
  printf("        <scope_slot> from Target <target_handle>\n");
  printf("    ss <target_handle> <scope_slot> <scope> [ip:port]: Set COMPONENT_SCOPE to\n");
  printf("        <scope> for Scope Slot <scope_slot> on Target <target_handle> with\n");
  printf("        optional static Broker address ip:port\n");
  printf("    sd <target_handle> <domain>: Set SEARCH_DOMAIN to <domain> on Target\n");
  printf("        <target_handle>\n");
  printf("    gel <target_handle>: Get ENDPOINT_LIST from Target <target_handle>\n");
  printf("    gelc <target_handle>: Get ENDPOINT_LIST_CHANGE from Target <target_handle>\n");
  printf("    ger <target_handle> <endpoint_id>: Get ENDPOINT_RESPONDERS for\n");
  printf("        <endpoint_id> from Target <target_handle>\n");
  printf("    gerc <target_handle> <endpoint_id>: Get ENDPOINT_RESPONDER_LIST_CHANGE\n");
  printf("        for <endpoint_id> from Target <target_handle>\n");
  printf("    gem <target_handle> <endpoint_id>: Get ENDPOINT_MODE for <endpoint_id>\n");
  printf("        from Target <target_handle>\n");
  printf("    sem <target_handle> <endpoint_id> <mode>: Set ENDPOINT_MODE to <mode>\n");
  printf("        for <endpoint_id> on Target <target_handle>\n");
  printf("    gelb <target_handle> <endpoint_id>: Get ENDPOINT_LABEL for <endpoint_id>\n");
  printf("        from Target <target_handle>\n");
  printf("    selb <target_handle> <endpoint_id> <label>: Set ENDPOINT_LABEL to\n");
  printf("        <label> for <endpoint_id> on Target <target_handle>\n");
  printf("    gbcf <target_handle> <endpoint_id> <responder_uid>: Get\n");
  printf("        BINDING_CONTROL_FIELDS for responder <responder_uid> (hex,\n");
  printf("        format manu:id, e.g. 4574:12345678) on <endpoint_id> from\n");
  printf("        Target <target_handle>. Use 'ger' to find responder UIDs.\n");
  printf("    gie <target_handle> <endpoint_id>: Get IDENTIFY_ENDPOINT for\n");
  printf("        <endpoint_id> from Target <target_handle>\n");
  printf("    sie <target_handle> <endpoint_id> <0|1>: Set IDENTIFY_ENDPOINT for\n");
  printf("        <endpoint_id> on Target <target_handle>\n");
  printf("    grte <target_handle> <endpoint_id>: Get RDM_TRAFFIC_ENABLE for\n");
  printf("        <endpoint_id> from Target <target_handle>\n");
  printf("    srte <target_handle> <endpoint_id> <0|1>: Set RDM_TRAFFIC_ENABLE for\n");
  printf("        <endpoint_id> on Target <target_handle>\n");
  printf("    q: Quit\n");
}

bool LlrpManagerExample::ParseCommand(const std::string& line)
{
  bool res = true;

  if (!line.empty())
  {
    switch (*(line.begin()))
    {
      case 'd':
        try
        {
          llrp::Manager::Handle manager_handle(std::stoi(line.substr(2)));
          Discover(manager_handle);
        }
        catch (const std::exception&)
        {
          printf("Command syntax: d <netint_handle>\n");
        }
        break;
      case 'p':
        if (line.length() >= 2)
        {
          if (line[1] == 't')
            PrintTargets();
          else if (line[1] == 'i')
            PrintNetints();
          else
            printf("Unrecognized command.\n");
        }
        else
        {
          printf("Unrecognized command.\n");
        }
        break;
      case 'i':
        try
        {
          int target_handle = std::stoi(line.substr(2));
          GetDeviceInfo(target_handle);
        }
        catch (const std::exception&)
        {
          printf("Command syntax: i <target_handle>\n");
        }
        break;
      case 'l':
        try
        {
          int target_handle = std::stoi(line.substr(2));
          GetDeviceLabel(target_handle);
        }
        catch (const std::exception&)
        {
          printf("Command syntax: l <target_handle>\n");
        }
        break;
      case 'm':
        try
        {
          int target_handle = std::stoi(line.substr(2));
          GetManufacturerLabel(target_handle);
        }
        catch (const std::exception&)
        {
          printf("Command syntax: m <target_handle>\n");
        }
        break;
      case 'c':
        try
        {
          int target_handle = std::stoi(line.substr(2));
          GetDeviceModelDescription(target_handle);
        }
        catch (const std::exception&)
        {
          printf("Command syntax: c <target_handle>\n");
        }
        break;
      case 'g':
      {
        size_t      sp = line.find(' ');
        std::string cmd = (sp == std::string::npos) ? line : line.substr(0, sp);
        std::string args = (sp == std::string::npos) ? std::string() : line.substr(sp + 1);

        if (cmd == "gi")
        {
          try
          {
            int target_handle = std::stoi(args);
            GetInterfaceList(target_handle);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gi <target_handle>\n");
          }
        }
        else if (cmd == "gfd")
        {
          try
          {
            int target_handle = std::stoi(args);
            GetFactoryDefaults(target_handle);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gfd <target_handle>\n");
          }
        }
        else if (cmd == "gd")
        {
          try
          {
            int target_handle = std::stoi(args);
            GetSearchDomain(target_handle);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gd <target_handle>\n");
          }
        }
        else if (cmd == "gel")
        {
          try
          {
            int target_handle = std::stoi(args);
            GetEndpointList(target_handle);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gel <target_handle>\n");
          }
        }
        else if (cmd == "gelc")
        {
          try
          {
            int target_handle = std::stoi(args);
            GetEndpointListChange(target_handle);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gelc <target_handle>\n");
          }
        }
        else if (cmd == "ger")
        {
          try
          {
            size_t sp2 = args.find_first_of(' ');
            int    target_handle = std::stoi(args);
            int    endpoint_id = std::stoi(args.substr(sp2 + 1));
            GetEndpointResponders(target_handle, endpoint_id);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: ger <target_handle> <endpoint_id>\n");
          }
        }
        else if (cmd == "gerc")
        {
          try
          {
            size_t sp2 = args.find_first_of(' ');
            int    target_handle = std::stoi(args);
            int    endpoint_id = std::stoi(args.substr(sp2 + 1));
            GetEndpointResponderListChange(target_handle, endpoint_id);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gerc <target_handle> <endpoint_id>\n");
          }
        }
        else if (cmd == "gem")
        {
          try
          {
            size_t sp2 = args.find_first_of(' ');
            int    target_handle = std::stoi(args);
            int    endpoint_id = std::stoi(args.substr(sp2 + 1));
            GetEndpointMode(target_handle, endpoint_id);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gem <target_handle> <endpoint_id>\n");
          }
        }
        else if (cmd == "gelb")
        {
          try
          {
            size_t sp2 = args.find_first_of(' ');
            int    target_handle = std::stoi(args);
            int    endpoint_id = std::stoi(args.substr(sp2 + 1));
            GetEndpointLabel(target_handle, endpoint_id);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gelb <target_handle> <endpoint_id>\n");
          }
        }
        else if (cmd == "gbcf")
        {
          try
          {
            size_t first_sp_pos = args.find_first_of(' ');
            size_t second_sp_pos = args.find_first_of(' ', first_sp_pos + 1);

            int         target_handle = std::stoi(args);
            int         endpoint_id = std::stoi(args.substr(first_sp_pos + 1));
            std::string uid_str = args.substr(second_sp_pos + 1);

            size_t colon_pos = uid_str.find(':');
            if (colon_pos == std::string::npos)
              throw std::invalid_argument("missing ':' in responder UID");

            uint16_t responder_manu =
                static_cast<uint16_t>(std::stoul(uid_str.substr(0, colon_pos), nullptr, 16));
            uint32_t responder_id =
                static_cast<uint32_t>(std::stoul(uid_str.substr(colon_pos + 1), nullptr, 16));

            GetBindingControlFields(target_handle, endpoint_id, responder_manu, responder_id);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gbcf <target_handle> <endpoint_id> <responder_uid manu:id, hex>\n");
          }
        }
        else if (cmd == "gie")
        {
          try
          {
            size_t sp2 = args.find_first_of(' ');
            int    target_handle = std::stoi(args);
            int    endpoint_id = std::stoi(args.substr(sp2 + 1));
            GetIdentifyEndpoint(target_handle, endpoint_id);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: gie <target_handle> <endpoint_id>\n");
          }
        }
        else if (cmd == "grte")
        {
          try
          {
            size_t sp2 = args.find_first_of(' ');
            int    target_handle = std::stoi(args);
            int    endpoint_id = std::stoi(args.substr(sp2 + 1));
            GetRdmTrafficEnable(target_handle, endpoint_id);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: grte <target_handle> <endpoint_id>\n");
          }
        }
        else
        {
          printf("Unrecognized command.\n");
        }
        break;
      }
      case 's':
      {
        size_t      sp = line.find(' ');
        std::string cmd = (sp == std::string::npos) ? line : line.substr(0, sp);
        std::string args = (sp == std::string::npos) ? std::string() : line.substr(sp + 1);

        if (cmd == "s")
        {
          try
          {
            size_t first_sp_pos = args.find_first_of(' ');
            int    target_handle = std::stoi(args);
            int    scope_slot = std::stoi(args.substr(first_sp_pos + 1));
            GetComponentScope(target_handle, scope_slot);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: s <target_handle> <scope_slot>\n");
          }
        }
        else if (cmd == "ss")
        {
          try
          {
            size_t first_sp_pos = args.find_first_of(' ');
            size_t second_sp_pos = args.find_first_of(' ', first_sp_pos + 1);
            size_t third_sp_pos = args.find_first_of(' ', second_sp_pos + 1);

            int target_handle = std::stoi(args);
            int scope_slot = std::stoi(args.substr(first_sp_pos + 1, second_sp_pos - (first_sp_pos + 1)));

            etcpal::SockAddr static_config;
            if (third_sp_pos != std::string::npos)
            {
              std::string ip_port = args.substr(third_sp_pos + 1);
              size_t      colon_pos = ip_port.find_first_of(':');
              if (colon_pos != std::string::npos)
              {
                std::string ip_str = ip_port.substr(0, colon_pos);
                static_config.SetAddress(etcpal::IpAddr::FromString(ip_str));
                if (static_config.IsValid())
                {
                  static_config.SetPort(static_cast<uint16_t>(std::stoi(ip_port.substr(colon_pos + 1))));
                }
                else
                {
                  throw std::invalid_argument("Invalid static IP address.");
                }
              }
              else
              {
                throw std::invalid_argument("Invalid static IP/port combo.");
              }
            }

            // Get and convert the scope
            std::string scope = args.substr(
                second_sp_pos + 1,
                (third_sp_pos == std::string::npos ? third_sp_pos : third_sp_pos - (second_sp_pos + 1)));
            SetComponentScope(target_handle, scope_slot, scope, static_config);
          }
          catch (const std::exception& e)
          {
            printf("Error occurred while parsing arguments: %s\n", e.what());
            printf("Command syntax: ss <target_handle> <scope_slot> <scope> [ip:port]\n");
          }
        }
        else if (cmd == "sf")
        {
          try
          {
            int target_handle = std::stoi(args);
            SetFactoryDefaults(target_handle);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: sf <target_handle>\n");
          }
        }
        else if (cmd == "si")
        {
          try
          {
            int target_handle = std::stoi(args);
            IdentifyDevice(target_handle);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: si <target_handle>\n");
          }
        }
        else if (cmd == "sl")
        {
          try
          {
            size_t      sp_pos = args.find_first_of(' ');
            int         target_handle = std::stoi(args);
            std::string label = args.substr(sp_pos + 1);
            SetDeviceLabel(target_handle, label.c_str());
          }
          catch (const std::exception&)
          {
            printf("Command syntax: sl <target_handle> <label>\n");
          }
        }
        else if (cmd == "sd")
        {
          try
          {
            size_t      sp_pos = args.find_first_of(' ');
            int         target_handle = std::stoi(args);
            std::string domain = args.substr(sp_pos + 1);
            SetSearchDomain(target_handle, domain);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: sd <target_handle> <domain>\n");
          }
        }
        else if (cmd == "sr")
        {
          try
          {
            int target_handle = std::stoi(args);
            SetResetDevice(target_handle);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: sr <target_handle>\n");
          }
        }
        else if (cmd == "sz")
        {
          try
          {
            size_t   sp_pos = args.find_first_of(' ');
            int      target_handle = std::stoi(args);
            unsigned interface_id = static_cast<unsigned>(std::stoi(args.substr(sp_pos + 1)));
            SetZeroconf(target_handle, interface_id);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: sz <target_handle> <interface_id>\n");
          }
        }
        else if (cmd == "sem")
        {
          try
          {
            size_t first_sp_pos = args.find_first_of(' ');
            size_t second_sp_pos = args.find_first_of(' ', first_sp_pos + 1);

            int target_handle = std::stoi(args);
            int endpoint_id = std::stoi(args.substr(first_sp_pos + 1));
            int mode = std::stoi(args.substr(second_sp_pos + 1));
            SetEndpointMode(target_handle, endpoint_id, mode);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: sem <target_handle> <endpoint_id> <mode>\n");
          }
        }
        else if (cmd == "selb")
        {
          try
          {
            size_t first_sp_pos = args.find_first_of(' ');
            size_t second_sp_pos = args.find_first_of(' ', first_sp_pos + 1);

            int         target_handle = std::stoi(args);
            int         endpoint_id = std::stoi(args.substr(first_sp_pos + 1));
            std::string label = args.substr(second_sp_pos + 1);
            SetEndpointLabel(target_handle, endpoint_id, label);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: selb <target_handle> <endpoint_id> <label>\n");
          }
        }
        else if (cmd == "sie")
        {
          try
          {
            size_t first_sp_pos = args.find_first_of(' ');
            size_t second_sp_pos = args.find_first_of(' ', first_sp_pos + 1);

            int target_handle = std::stoi(args);
            int endpoint_id = std::stoi(args.substr(first_sp_pos + 1));
            int identify = std::stoi(args.substr(second_sp_pos + 1));
            SetIdentifyEndpoint(target_handle, endpoint_id, identify != 0);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: sie <target_handle> <endpoint_id> <0|1>\n");
          }
        }
        else if (cmd == "srte")
        {
          try
          {
            size_t first_sp_pos = args.find_first_of(' ');
            size_t second_sp_pos = args.find_first_of(' ', first_sp_pos + 1);

            int target_handle = std::stoi(args);
            int endpoint_id = std::stoi(args.substr(first_sp_pos + 1));
            int enable = std::stoi(args.substr(second_sp_pos + 1));
            SetRdmTrafficEnable(target_handle, endpoint_id, enable != 0);
          }
          catch (const std::exception&)
          {
            printf("Command syntax: srte <target_handle> <endpoint_id> <0|1>\n");
          }
        }
        else
        {
          printf("Unrecognized command.\n");
        }
        break;
      }
      case 'q':
        res = false;
        break;
      case '?':
        PrintCommandList();
        break;
      default:
        printf("Unrecognized command.\n");
        break;
    }
  }
  return res;
}

void LlrpManagerExample::Discover(llrp::Manager::Handle manager_handle)
{
  auto mgr_pair = managers_.find(manager_handle);
  if (mgr_pair == managers_.end())
  {
    printf("Network interface handle not found.\n");
    return;
  }

  targets_.clear();

  active_manager_ = manager_handle;
  discovery_active_ = true;

  printf("Starting LLRP discovery...\n");
  auto res = mgr_pair->second.manager.StartDiscovery();
  if (res)
  {
    while (discovery_active_)
    {
      etcpal::Thread::Sleep(100);
    }
    printf("LLRP Discovery finished.\n");
  }
  else
  {
    printf("Error starting LLRP Discovery: '%s'\n", res.ToCString());
  }
}

void LlrpManagerExample::PrintTargets()
{
  printf("Handle %-13s %-36s %-15s %s\n", "UID", "CID", "Type", "Hardware ID");
  for (const auto& target : targets_)
  {
    const auto& prot_info = target.second.prot_info;
    printf("%-6d %s %s %-15s %s\n", target.first, prot_info.uid.ToString().c_str(), prot_info.cid.ToString().c_str(),
           llrp_component_type_to_string(prot_info.component_type), prot_info.hardware_address.ToString().c_str());
  }
}

void LlrpManagerExample::PrintNetints()
{
  printf("Handle %-30s %-17s Name\n", "Address", "MAC");
  for (const auto& sock_pair : managers_)
  {
    const EtcPalNetintInfo& info = sock_pair.second.netint_info;
    printf("%-6d %-30s %s %s\n", sock_pair.first.value(), etcpal::IpAddr(info.addr).ToString().c_str(),
           etcpal::MacAddr(info.mac).ToString().c_str(), info.friendly_name);
  }
}

void LlrpManagerExample::GetDeviceInfo(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E120_DEVICE_INFO);
      if (response_data.size() == 19)
      {
        const uint8_t* cur_ptr = response_data.data();
        printf("Device info:\n");
        printf("  RDM Protocol Version: %d.%d\n", cur_ptr[0], cur_ptr[1]);
        cur_ptr += 2;
        printf("  Device Model ID: %d (0x%04x)\n", etcpal_unpack_u16b(cur_ptr), etcpal_unpack_u16b(cur_ptr));
        cur_ptr += 2;
        printf("  Product Category:\n");
        printf("    Coarse: %d (0x%02x)\n", *cur_ptr, *cur_ptr);
        ++cur_ptr;
        printf("    Fine: %d (0x%02x)\n", *cur_ptr, *cur_ptr);
        ++cur_ptr;
        printf("  Software Version ID: %d (0x%08x)\n", etcpal_unpack_u32b(cur_ptr), etcpal_unpack_u32b(cur_ptr));
        cur_ptr += 4;
        printf("  DMX512 Footprint: %d\n", etcpal_unpack_u16b(cur_ptr));
        cur_ptr += 2;
        printf("  DMX512 Personality:\n");
        printf("    Current: %d\n", *cur_ptr++);
        printf("    Total: %d\n", *cur_ptr++);
        uint16_t dmx_start_addr = etcpal_unpack_u16b(cur_ptr);
        if (dmx_start_addr == 0xffff)
          printf("  DMX512 Start Address: N/A\n");
        else
          printf("  DMX512 Start Address: %d\n", dmx_start_addr);
        cur_ptr += 2;
        printf("  Subdevice Count: %d\n", etcpal_unpack_u16b(cur_ptr));
        cur_ptr += 2;
        printf("  Sensor Count: %d\n", *cur_ptr);
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending DEVICE_INFO command.\n");
  }
}

void LlrpManagerExample::GetDeviceLabel(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E120_DEVICE_LABEL);
      if (!response_data.empty())
      {
        std::string dev_label(reinterpret_cast<char*>(response_data.data()), response_data.size());
        printf("Device label: %s\n", dev_label.c_str());
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending DEVICE_LABEL command.\n");
  }
}

void LlrpManagerExample::GetManufacturerLabel(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      auto response_data =
          GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E120_MANUFACTURER_LABEL);
      if (!response_data.empty())
      {
        std::string manu_label(reinterpret_cast<char*>(response_data.data()), response_data.size());
        printf("Manufacturer label: %s\n", manu_label.c_str());
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending MANUFACTURER_LABEL command.\n");
  }
}

void LlrpManagerExample::GetDeviceModelDescription(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      auto response_data =
          GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E120_DEVICE_MODEL_DESCRIPTION);
      if (!response_data.empty())
      {
        std::string dev_model_desc(reinterpret_cast<char*>(response_data.data()), response_data.size());
        printf("Device model description: %s\n", dev_model_desc.c_str());
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending DEVICE_MODEL_DESCRIPTION command.\n");
  }
}

void LlrpManagerExample::GetComponentScope(int target_handle, int scope_slot)
{
  if (scope_slot < 1 || scope_slot > 65535)
  {
    printf("Invalid scope slot.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t scope_slot_buf[2];
      etcpal_pack_u16b(scope_slot_buf, static_cast<uint16_t>(scope_slot));

      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E133_COMPONENT_SCOPE,
                                             scope_slot_buf, 2);

      if (response_data.size() >= (2 + E133_SCOPE_STRING_PADDED_LENGTH + 1 + 4 + 16 + 2))
      {
        const uint8_t* cur_ptr = response_data.data();

        uint16_t slot = etcpal_unpack_u16b(cur_ptr);
        cur_ptr += 2;

        char scope_string[E133_SCOPE_STRING_PADDED_LENGTH] = {};
        memcpy(scope_string, cur_ptr, E133_SCOPE_STRING_PADDED_LENGTH - 1);
        cur_ptr += E133_SCOPE_STRING_PADDED_LENGTH;

        uint8_t          static_config_type = *cur_ptr++;
        etcpal::SockAddr sockaddr;

        printf("Scope for slot %d: %s\n", slot, scope_string);
        switch (static_config_type)
        {
          case E133_STATIC_CONFIG_IPV4:
            sockaddr.SetAddress(etcpal_unpack_u32b(cur_ptr));
            cur_ptr += 4 + 16;
            sockaddr.SetPort(etcpal_unpack_u16b(cur_ptr));
            printf("Static Broker IPv4 for slot %d: %s\n", slot, sockaddr.ToString().c_str());
            break;
          case E133_STATIC_CONFIG_IPV6:
            cur_ptr += 4;
            sockaddr.SetAddress(cur_ptr);
            cur_ptr += 16;
            sockaddr.SetPort(etcpal_unpack_u16b(cur_ptr));
            printf("Static Broker IPv6 for slot %d: %s\n", slot, sockaddr.ToString().c_str());
            break;
          case E133_NO_STATIC_CONFIG:
          default:
            printf("No static Broker config.\n");
            break;
        }
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending COMPONENT_SCOPE command.\n");
  }
}

void LlrpManagerExample::GetSearchDomain(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      auto response_data =
          GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E133_SEARCH_DOMAIN);
      if (!response_data.empty())
      {
        std::string search_domain(reinterpret_cast<char*>(response_data.data()), response_data.size());
        printf("Search domain: %s\n", search_domain.c_str());
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending SEARCH_DOMAIN command.\n");
  }
}

void LlrpManagerExample::IdentifyDevice(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t identifying = (target->second.identifying ? 0 : 1);
      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E120_IDENTIFY_DEVICE, &identifying, 1))
      {
        target->second.identifying = !target->second.identifying;
        printf("Target is %sidentifying\n", target->second.identifying ? "" : "not ");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
}

void LlrpManagerExample::SetDeviceLabel(int target_handle, const std::string& label)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t label_truncated_size = (label.size() > 32 ? 32 : static_cast<uint8_t>(label.size()));
      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E120_DEVICE_LABEL,
                          reinterpret_cast<const uint8_t*>(label.c_str()), label_truncated_size))
      {
        printf("Set device label successfully.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending COMPONENT_SCOPE command.\n");
  }
}

void LlrpManagerExample::SetResetDevice(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E120_RESET_DEVICE))
      {
        printf("Reset device successfully.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending RESET_DEVICE command.\n");
  }
}

void LlrpManagerExample::GetInterfaceList(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      auto response_data =
          GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E137_2_LIST_INTERFACES);

      if (response_data.size() <= 0xe6)
      {
        const uint8_t* cur_ptr = response_data.data();
        printf("List interfaces:\n");

        while (static_cast<size_t>(cur_ptr - response_data.data()) < response_data.size())
        {
          printf("  0x%08x", etcpal_unpack_u32b(cur_ptr));
          cur_ptr += 4;
          printf(" 0x%04x\n", etcpal_unpack_u16b(cur_ptr));
          cur_ptr += 2;
        }
      }
      else
      {
        printf("List interfaces response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending LIST_INTERFACES command.\n");
  }
}

void LlrpManagerExample::SetZeroconf(int target_handle, unsigned interface_id)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t data_buf[5];
      etcpal_pack_u32b(data_buf, static_cast<uint32_t>(interface_id));
      data_buf[4] = 1;

      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E137_2_IPV4_ZEROCONF_MODE, data_buf, 5))
      {
        printf("Zeroconf successfully.\n");
      }

      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E137_2_INTERFACE_APPLY_CONFIGURATION,
                          data_buf, 4))
      {
        printf("Interface apply configuration successfully.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending IPV4_ZEROCONF_MODE command.\n");
  }
}

// ── FACTORY_DEFAULTS (GET) ────────────────────────────────────────────────
// Request:  no param data.
// Response: uint8_t boolean — 1 if Target is currently at factory defaults.
void LlrpManagerExample::GetFactoryDefaults(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      auto response_data =
          GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E120_FACTORY_DEFAULTS);

      if (response_data.size() >= 1)
      {
        printf("Target is %s factory defaults\n", response_data[0] != 0 ? "at" : "not at");
      }
      else
      {
        printf("Factory defaults response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending FACTORY_DEFAULTS command.\n");
  }
}

void LlrpManagerExample::SetFactoryDefaults(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E120_FACTORY_DEFAULTS))
      {
        printf("Factory defaults successfully.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending FACTORY_DEFAULTS command.\n");
  }
}

#define COMPONENT_SCOPE_PDL (2 + E133_SCOPE_STRING_PADDED_LENGTH + 1 + 4 + 16 + 2)

void LlrpManagerExample::SetComponentScope(int                     target_handle,
                                           int                     scope_slot,
                                           const std::string&      scope_utf8,
                                           const etcpal::SockAddr& static_config)
{
  if (scope_slot < 1 || scope_slot > 65535)
  {
    printf("Invalid scope slot.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t data[COMPONENT_SCOPE_PDL] = {0};

      uint8_t* cur_ptr = data;
      etcpal_pack_u16b(cur_ptr, static_cast<uint16_t>(scope_slot));
      cur_ptr += 2;
      strncpy((char*)cur_ptr, scope_utf8.c_str(), E133_SCOPE_STRING_PADDED_LENGTH);
      cur_ptr += E133_SCOPE_STRING_PADDED_LENGTH;
      if (static_config.IsV4())
      {
        *cur_ptr++ = E133_STATIC_CONFIG_IPV4;
        etcpal_pack_u32b(cur_ptr, static_config.v4_data());
        cur_ptr += 4 + 16;
        etcpal_pack_u16b(cur_ptr, static_config.port());
      }
      else if (static_config.IsV6())
      {
        *cur_ptr++ = E133_STATIC_CONFIG_IPV6;
        cur_ptr += 4;
        memcpy(cur_ptr, static_config.v6_data(), 16);
        cur_ptr += 16;
        etcpal_pack_u16b(cur_ptr, static_config.port());
      }
      else
      {
        *cur_ptr = E133_NO_STATIC_CONFIG;
      }

      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E133_COMPONENT_SCOPE, data,
                          COMPONENT_SCOPE_PDL))
      {
        printf("Set scope successfully.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending COMPONENT_SCOPE command.\n");
  }
}

void LlrpManagerExample::SetSearchDomain(int target_handle, const std::string& domain_utf8)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t domain_truncated_size =
          (domain_utf8.size() > (E133_DOMAIN_STRING_PADDED_LENGTH - 1)
               ? static_cast<uint8_t>(E133_DOMAIN_STRING_PADDED_LENGTH - 1)
               : static_cast<uint8_t>(domain_utf8.size()));
      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E133_SEARCH_DOMAIN,
                          reinterpret_cast<const uint8_t*>(domain_utf8.c_str()), domain_truncated_size))
      {
        printf("Set search domain successfully.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending SEARCH_DOMAIN command.\n");
  }
}

// ═══════════════════════════════════════════════════════════════════════════
// E1.37-7 endpoint PID getters/setters
// ═══════════════════════════════════════════════════════════════════════════

// ── ENDPOINT_LIST (GET only) ───────────────────────────────────────────────
void LlrpManagerExample::GetEndpointList(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      auto response_data =
          GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E137_7_ENDPOINT_LIST);

      if (response_data.size() >= 4)
      {
        const uint8_t* cur_ptr = response_data.data();
        uint32_t       change_number = etcpal_unpack_u32b(cur_ptr);
        cur_ptr += 4;

        printf("Endpoint list change number: %u\n", change_number);
        printf("Endpoints:\n");
        while (static_cast<size_t>(cur_ptr - response_data.data()) + 3 <= response_data.size())
        {
          uint16_t endpoint_id = etcpal_unpack_u16b(cur_ptr);
          cur_ptr += 2;
          uint8_t endpoint_type = *cur_ptr++;
          printf("  Endpoint %u, type %s\n", endpoint_id,
                 endpoint_type == 0x02 ? "Physical" : (endpoint_type == 0x01 ? "Virtual" : "Unknown"));
        }
      }
      else
      {
        printf("Endpoint list response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending ENDPOINT_LIST command.\n");
  }
}

// ── ENDPOINT_LIST_CHANGE (GET only) ───────────────────────────────────────
void LlrpManagerExample::GetEndpointListChange(int target_handle)
{
  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      auto response_data =
          GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info, E137_7_ENDPOINT_LIST_CHANGE);

      if (response_data.size() >= 4)
      {
        printf("Endpoint list change number: %u\n", etcpal_unpack_u32b(response_data.data()));
      }
      else
      {
        printf("Endpoint list change response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending ENDPOINT_LIST_CHANGE command.\n");
  }
}

// ── ENDPOINT_RESPONDERS (GET only) ────────────────────────────────────────
void LlrpManagerExample::GetEndpointResponders(int target_handle, int endpoint_id)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t endpoint_id_buf[2];
      etcpal_pack_u16b(endpoint_id_buf, static_cast<uint16_t>(endpoint_id));

      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info,
                                             E137_7_ENDPOINT_RESPONDERS, endpoint_id_buf, 2);

      if (response_data.size() >= 6)
      {
        const uint8_t* cur_ptr = response_data.data();
        uint16_t       resp_endpoint_id = etcpal_unpack_u16b(cur_ptr);
        cur_ptr += 2;
        uint32_t change_number = etcpal_unpack_u32b(cur_ptr);
        cur_ptr += 4;

        printf("Endpoint %u responder list change number: %u\n", resp_endpoint_id, change_number);
        printf("Responders:\n");
        while (static_cast<size_t>(cur_ptr - response_data.data()) + 6 <= response_data.size())
        {
          uint16_t manu_id = etcpal_unpack_u16b(cur_ptr);
          cur_ptr += 2;
          uint32_t dev_id = etcpal_unpack_u32b(cur_ptr);
          cur_ptr += 4;
          printf("  %04x:%08x\n", manu_id, dev_id);
        }
      }
      else
      {
        printf("Endpoint responders response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending ENDPOINT_RESPONDERS command.\n");
  }
}

// ── ENDPOINT_RESPONDER_LIST_CHANGE (GET only) ─────────────────────────────
void LlrpManagerExample::GetEndpointResponderListChange(int target_handle, int endpoint_id)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t endpoint_id_buf[2];
      etcpal_pack_u16b(endpoint_id_buf, static_cast<uint16_t>(endpoint_id));

      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info,
                                             E137_7_ENDPOINT_RESPONDER_LIST_CHANGE, endpoint_id_buf, 2);

      if (response_data.size() >= 6)
      {
        uint16_t resp_endpoint_id = etcpal_unpack_u16b(response_data.data());
        uint32_t change_number = etcpal_unpack_u32b(response_data.data() + 2);

        printf("Endpoint %u responder list change number: %u\n", resp_endpoint_id, change_number);
      }
      else
      {
        printf("Endpoint responder list change response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending ENDPOINT_RESPONDER_LIST_CHANGE command.\n");
  }
}

// ── ENDPOINT_MODE (GET) ───────────────────────────────────────────────────
void LlrpManagerExample::GetEndpointMode(int target_handle, int endpoint_id)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t endpoint_id_buf[2];
      etcpal_pack_u16b(endpoint_id_buf, static_cast<uint16_t>(endpoint_id));

      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info,
                                             E137_7_ENDPOINT_MODE, endpoint_id_buf, 2);

      if (response_data.size() >= 3)
      {
        uint16_t resp_endpoint_id = etcpal_unpack_u16b(response_data.data());
        uint8_t  mode = response_data[2];
        printf("Endpoint %u mode: %u\n", resp_endpoint_id, mode);
      }
      else
      {
        printf("Endpoint mode response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending ENDPOINT_MODE command.\n");
  }
}

// ── ENDPOINT_MODE (SET) ───────────────────────────────────────────────────
// Note: Fakeway's default responder currently NACKs this with
// kRdmNRUnsupportedCommandClass, since runtime direction reversal is not
// supported. The command is still exposed here so the Manager can be used
// to exercise/verify that NACK behavior, or to test against responders that
// do support it.
void LlrpManagerExample::SetEndpointMode(int target_handle, int endpoint_id, int mode)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }
  if (mode < 0 || mode > 0xff)
  {
    printf("Invalid mode.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t data[3];
      etcpal_pack_u16b(data, static_cast<uint16_t>(endpoint_id));
      data[2] = static_cast<uint8_t>(mode);

      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E137_7_ENDPOINT_MODE, data, 3))
      {
        printf("Set endpoint mode successfully.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending ENDPOINT_MODE command.\n");
  }
}

// ── ENDPOINT_LABEL (GET) ──────────────────────────────────────────────────
void LlrpManagerExample::GetEndpointLabel(int target_handle, int endpoint_id)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t endpoint_id_buf[2];
      etcpal_pack_u16b(endpoint_id_buf, static_cast<uint16_t>(endpoint_id));

      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info,
                                             E137_7_ENDPOINT_LABEL, endpoint_id_buf, 2);

      if (response_data.size() >= 2)
      {
        uint16_t    resp_endpoint_id = etcpal_unpack_u16b(response_data.data());
        std::string label(reinterpret_cast<const char*>(response_data.data() + 2), response_data.size() - 2);
        printf("Endpoint %u label: %s\n", resp_endpoint_id, label.c_str());
      }
      else
      {
        printf("Endpoint label response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending ENDPOINT_LABEL command.\n");
  }
}

// ── ENDPOINT_LABEL (SET) ──────────────────────────────────────────────────
void LlrpManagerExample::SetEndpointLabel(int target_handle, int endpoint_id, const std::string& label)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t               label_truncated_size = (label.size() > 32 ? 32 : static_cast<uint8_t>(label.size()));
      std::vector<uint8_t>  data(2 + label_truncated_size);
      etcpal_pack_u16b(data.data(), static_cast<uint16_t>(endpoint_id));
      memcpy(data.data() + 2, label.c_str(), label_truncated_size);

      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E137_7_ENDPOINT_LABEL, data.data(),
                          static_cast<uint8_t>(data.size())))
      {
        printf("Set endpoint label successfully.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending ENDPOINT_LABEL command.\n");
  }
}

// ── BINDING_CONTROL_FIELDS (GET only) ────────────────────────────────────
// Request:  endpoint_id (u16) + responder_uid.manu (u16) + responder_uid.id (u32)  = 8 bytes
// Response: endpoint_id (u16) + responder_uid (6) + control_field (u16) + binding_uid (6) = 16 bytes
void LlrpManagerExample::GetBindingControlFields(int target_handle, int endpoint_id, uint16_t responder_manu,
                                                 uint32_t responder_id)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t request_buf[8];
      etcpal_pack_u16b(request_buf, static_cast<uint16_t>(endpoint_id));
      etcpal_pack_u16b(request_buf + 2, responder_manu);
      etcpal_pack_u32b(request_buf + 4, responder_id);

      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info,
                                             E137_7_BINDING_CONTROL_FIELDS, request_buf, 8);

      if (response_data.size() >= 16)
      {
        const uint8_t* cur_ptr = response_data.data();
        uint16_t resp_endpoint_id = etcpal_unpack_u16b(cur_ptr);  cur_ptr += 2;
        uint16_t resp_manu = etcpal_unpack_u16b(cur_ptr);         cur_ptr += 2;
        uint32_t resp_id = etcpal_unpack_u32b(cur_ptr);           cur_ptr += 4;
        uint16_t control_field = etcpal_unpack_u16b(cur_ptr);     cur_ptr += 2;
        uint16_t binding_manu = etcpal_unpack_u16b(cur_ptr);      cur_ptr += 2;
        uint32_t binding_id = etcpal_unpack_u32b(cur_ptr);        cur_ptr += 4;

        printf("Endpoint %u, responder %04x:%08x\n", resp_endpoint_id, resp_manu, resp_id);
        printf("  Control field: 0x%04x\n", control_field);
        if (binding_manu == 0 && binding_id == 0)
          printf("  Binding UID:    (none)\n");
        else
          printf("  Binding UID:    %04x:%08x\n", binding_manu, binding_id);
      }
      else
      {
        printf("Binding control fields response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending BINDING_CONTROL_FIELDS command.\n");
  }
}

// ── IDENTIFY_ENDPOINT (GET) ───────────────────────────────────────────────
void LlrpManagerExample::GetIdentifyEndpoint(int target_handle, int endpoint_id)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t endpoint_id_buf[2];
      etcpal_pack_u16b(endpoint_id_buf, static_cast<uint16_t>(endpoint_id));

      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info,
                                             E137_7_IDENTIFY_ENDPOINT, endpoint_id_buf, 2);

      if (response_data.size() >= 3)
      {
        uint16_t resp_endpoint_id = etcpal_unpack_u16b(response_data.data());
        printf("Endpoint %u is %sidentifying\n", resp_endpoint_id, response_data[2] != 0 ? "" : "not ");
      }
      else
      {
        printf("Identify endpoint response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending IDENTIFY_ENDPOINT command.\n");
  }
}

// ── IDENTIFY_ENDPOINT (SET) ───────────────────────────────────────────────
void LlrpManagerExample::SetIdentifyEndpoint(int target_handle, int endpoint_id, bool identify)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t data[3];
      etcpal_pack_u16b(data, static_cast<uint16_t>(endpoint_id));
      data[2] = identify ? 1 : 0;

      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E137_7_IDENTIFY_ENDPOINT, data, 3))
      {
        printf("Endpoint %d is %sidentifying\n", endpoint_id, identify ? "" : "not ");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending IDENTIFY_ENDPOINT command.\n");
  }
}

// ── RDM_TRAFFIC_ENABLE (GET) ──────────────────────────────────────────────
void LlrpManagerExample::GetRdmTrafficEnable(int target_handle, int endpoint_id)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t endpoint_id_buf[2];
      etcpal_pack_u16b(endpoint_id_buf, static_cast<uint16_t>(endpoint_id));

      auto response_data = GetDataFromTarget(mgr_pair->second.manager, target->second.prot_info,
                                             E137_7_RDM_TRAFFIC_ENABLE, endpoint_id_buf, 2);

      if (response_data.size() >= 3)
      {
        uint16_t resp_endpoint_id = etcpal_unpack_u16b(response_data.data());
        printf("Endpoint %u RDM traffic is %s\n", resp_endpoint_id, response_data[2] != 0 ? "enabled" : "disabled");
      }
      else
      {
        printf("RDM traffic enable response malformed.\n");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending RDM_TRAFFIC_ENABLE command.\n");
  }
}

// ── RDM_TRAFFIC_ENABLE (SET) ──────────────────────────────────────────────
void LlrpManagerExample::SetRdmTrafficEnable(int target_handle, int endpoint_id, bool enable)
{
  if (endpoint_id < 0 || endpoint_id > 0xffff)
  {
    printf("Invalid endpoint id.\n");
    return;
  }

  auto mgr_pair = managers_.find(active_manager_);
  if (mgr_pair != managers_.end())
  {
    auto target = targets_.find(target_handle);
    if (target != targets_.end())
    {
      uint8_t data[3];
      etcpal_pack_u16b(data, static_cast<uint16_t>(endpoint_id));
      data[2] = enable ? 1 : 0;

      if (SetDataOnTarget(mgr_pair->second.manager, target->second.prot_info, E137_7_RDM_TRAFFIC_ENABLE, data, 3))
      {
        printf("Endpoint %d RDM traffic %s\n", endpoint_id, enable ? "enabled" : "disabled");
      }
    }
    else
    {
      printf("Target handle %d not found\n", target_handle);
    }
  }
  else
  {
    printf("Error sending RDM_TRAFFIC_ENABLE command.\n");
  }
}

void LlrpManagerExample::HandleLlrpTargetDiscovered(llrp::Manager::Handle /*handle*/,
                                                    const llrp::DiscoveredTarget& target)
{
  if (discovery_active_)
  {
    int next_target_handle = targets_.empty() ? 0 : targets_.rbegin()->first + 1;
    printf("Adding LLRP Target, UID %s, with handle %d\n", target.uid.ToString().c_str(), next_target_handle);

    TargetInfo new_target_info;
    new_target_info.prot_info = target;
    targets_[next_target_handle] = new_target_info;
  }
}

void LlrpManagerExample::HandleLlrpDiscoveryFinished(llrp::Manager::Handle /*handle*/)
{
  discovery_active_ = false;
}

void LlrpManagerExample::HandleLlrpRdmResponse(llrp::Manager::Handle handle, const llrp::RdmResponse& resp)
{
  if (handle == active_manager_ && active_response_handler_)
    active_response_handler_(resp);
}

std::vector<uint8_t> LlrpManagerExample::GetDataFromTarget(llrp::Manager&                manager,
                                                           const llrp::DiscoveredTarget& target,
                                                           uint16_t                      param_id,
                                                           const uint8_t*                data,
                                                           uint8_t                       data_len)
{
  std::vector<uint8_t> to_return;

  llrp::SavedRdmResponse response;
  active_response_handler_ = [&](const llrp::RdmResponse& resp) { response = resp.Save(); };

  auto seq_num = manager.SendGetCommand(target.address(), param_id, data, data_len);
  if (seq_num)
  {
    etcpal::Timer resp_timer(LLRP_TIMEOUT_MS);
    while (!resp_timer.IsExpired())
    {
      if (response.IsValid())
        break;
      etcpal::Thread::Sleep(100);
    }

    if (response.IsValid())
    {
      if (response.seq_num() == *seq_num && response.IsGetResponse() && response.param_id() == param_id)
      {
        // We got a response.
        if (response.IsAck())
          to_return.assign(response.data(), response.data() + response.data_len());
        else if (response.IsNack())
          printf("Received RDM NACK with reason '%s'\n", response.GetNackReason()->ToCString());
        else
          printf("Received LLRP RDM response with illegal response type %d\n", response.response_type());
      }
      else
      {
        printf("Received unexpected RDM response.\n");
      }
    }
    else
    {
      printf("Timed out waiting for RDM response.\n");
    }
  }
  else
  {
    printf("Error sending RDM command: '%s'\n", seq_num.error().ToCString());
  }

  return to_return;
}

bool LlrpManagerExample::SetDataOnTarget(llrp::Manager&                manager,
                                         const llrp::DiscoveredTarget& target,
                                         uint16_t                      param_id,
                                         const uint8_t*                data,
                                         uint8_t                       data_len)
{
  llrp::SavedRdmResponse response;
  active_response_handler_ = [&](const llrp::RdmResponse& resp) { response = resp.Save(); };

  auto seq_num = manager.SendSetCommand(target.address(), param_id, data, data_len);
  if (seq_num)
  {
    etcpal::Timer resp_timer(LLRP_TIMEOUT_MS);
    while (!resp_timer.IsExpired())
    {
      if (response.IsValid())
        break;
      etcpal::Thread::Sleep(100);
    }

    if (response.IsValid())
    {
      if (response.seq_num() == *seq_num && response.IsSetResponse() && response.param_id() == param_id)
      {
        // We got a response.
        if (response.IsAck())
          return true;
        else if (response.IsNack())
          printf("Received RDM NACK with reason '%s'\n", response.GetNackReason()->ToCString());
        else
          printf("Received LLRP RDM response with illegal response type %d\n", response.response_type());
      }
      else
      {
        printf("Received unexpected RDM response.\n");
      }
    }
    else
    {
      printf("Timed out waiting for RDM response.\n");
    }
  }
  else
  {
    printf("Error sending RDM command: '%s'\n", seq_num.error().ToCString());
  }

  return false;
}