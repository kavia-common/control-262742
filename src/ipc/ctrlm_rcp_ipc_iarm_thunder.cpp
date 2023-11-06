/*
 * If not stated otherwise in this file or this component's license file the
 * following copyright and licenses apply:
 *
 * Copyright 2015 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
*/

#include "algorithm"
#include "ctrlm_rcp_ipc_iarm_thunder.h"
#include "ctrlm_network.h"
#include "irMgr.h"
#include "ctrlm_log.h"

using namespace rcp_json_keys;
using namespace rcp_net_status_json_keys;

std::mutex                                     ctrlm_rcp_ipc_iarm_thunder_t::instance_mutex_;
std::atomic_bool                               ctrlm_rcp_ipc_iarm_thunder_t::atomic_running_{false};
std::unique_ptr<ctrlm_rcp_ipc_iarm_thunder_t>  ctrlm_rcp_ipc_iarm_thunder_t::instance_ = nullptr;

ctrlm_rcp_ipc_iarm_thunder_t::ctrlm_rcp_ipc_iarm_thunder_t() : ctrlm_ipc_iarm_t()
{
    XLOGD_INFO("");
}

ctrlm_rcp_ipc_iarm_thunder_t::~ctrlm_rcp_ipc_iarm_thunder_t()
{
    XLOGD_INFO("");
}

ctrlm_rcp_ipc_iarm_thunder_t *ctrlm_rcp_ipc_iarm_thunder_t::get_instance()
{
    std::lock_guard<std::mutex> lock(instance_mutex_);
    if (instance_ == nullptr) {
        instance_.reset(new ctrlm_rcp_ipc_iarm_thunder_t());
    }
    return instance_.get();
}

bool ctrlm_rcp_ipc_iarm_thunder_t::register_ipc() const
{
    bool ret = true;

    if (is_running(atomic_running_)) {
        XLOGD_INFO("IARM calls for RCP methods already registered!");
        return ret;
    }

    if(!register_iarm_call(CTRLM_MAIN_IARM_CALL_START_PAIRING,           start_pairing))           ret = false;
    if(!register_iarm_call(CTRLM_MAIN_IARM_CALL_GET_RCU_STATUS,          get_net_status))          ret = false;
    if(!register_iarm_call(CTRLM_MAIN_IARM_CALL_LAST_KEYPRESS_GET,       get_last_keypress))       ret = false;
    if(!register_iarm_call(CTRLM_MAIN_IARM_CALL_FIND_MY_REMOTE,          find_my_remote))          ret = false;
    if(!register_iarm_call(CTRLM_MAIN_IARM_CALL_FACTORY_RESET,           factory_reset))           ret = false;
    if(!register_iarm_call(CTRLM_MAIN_IARM_CALL_WRITE_RCU_WAKEUP_CONFIG, write_rcu_wakeup_config)) ret = false;

    turn_on(atomic_running_);

    return(ret);
}

void ctrlm_rcp_ipc_iarm_thunder_t::deregister_ipc() const
{
    turn_off(atomic_running_);
}

bool ctrlm_rcp_ipc_iarm_thunder_t::on_status(const ctrlm_rcp_ipc_net_status_t &net_status) const
{
    if (!is_running(atomic_running_)) {
        XLOGD_ERROR("IARM Call received when IARM component in stopped/terminated state");
        return(false);
    }

    if (net_status.get_api_revision() != CTRLM_BLE_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("Wrong ctrlm BLE API revision - should be %d, event is %d", CTRLM_BLE_IARM_BUS_API_REVISION, net_status.get_api_revision());
        return(false);
    }

    json_t *ret = json_object();
    int err = 0;

    err |= json_object_set_new_nocheck(ret, STATUS, net_status.to_json());

    if (err) {
        XLOGD_ERROR("JSON object set error");
        json_decref(ret);
        return(false);
    }

    return broadcast_iarm_event(CTRLM_MAIN_IARM_BUS_NAME, CTRLM_RCU_IARM_EVENT_RCU_STATUS, ret);
}

IARM_Result_t ctrlm_rcp_ipc_iarm_thunder_t::start_pairing(void *arg)
{
    XLOGD_INFO("");

    if (!is_running(atomic_running_)) {
        XLOGD_ERROR("IARM Call received when IARM component in stopped/terminated state");
        return(IARM_RESULT_INVALID_STATE);
    }

    ctrlm_main_iarm_call_json_t *call_data = static_cast<ctrlm_main_iarm_call_json_t *>(arg);

    if (!call_data || call_data->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("NULL parameter");
        return(IARM_RESULT_INVALID_PARAM);
    }

    json_t *payload = json_loads(call_data->payload, JSON_DECODE_ANY, NULL);
    json_config config(payload);

    if (!payload || !config.current_object_get()) {
        XLOGD_ERROR("Bad payload from call data");
        return(IARM_RESULT_INVALID_PARAM);
    }

    int net_type = 0;
    if(!config.config_value_get(NET_TYPE, net_type)) {
        XLOGD_ERROR("Missing %s parameter", NET_TYPE);
        return(IARM_RESULT_INVALID_PARAM);
    }

    int timeout = 0;
    if(!config.config_value_get(TIMEOUT, timeout)) {
        XLOGD_INFO("Missing %s parameter - defaulting to no timeout (0s)", TIMEOUT);
    }

    ctrlm_iarm_call_StartPairing_params_t params = {};
    params.network_id = ctrlm_network_id_get(static_cast<ctrlm_network_type_t>(net_type));
    params.timeout    = timeout;

    sync_send_netw_handler_to_main_queue<ctrlm_iarm_call_StartPairing_params_t *,
                                         ctrlm_main_queue_msg_start_pairing_t>
                                        (&params,
                                        (ctrlm_msg_handler_network_t)&ctrlm_obj_network_t::req_process_start_pairing);

    json_t *ret = json_object();
    int err = 0;

    err |= json_object_set_new_nocheck(ret, SUCCESS, json_boolean(params.result == CTRLM_IARM_CALL_RESULT_SUCCESS));

    if (err) {
        XLOGD_ERROR("JSON object set error");
        json_decref(ret);
        return(IARM_RESULT_INVALID_STATE);
    }

    if (!ctrlm_json_to_iarm_call_data_result(ret, call_data)) {
        json_decref(ret);
        return(IARM_RESULT_INVALID_STATE);
    }

    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_rcp_ipc_iarm_thunder_t::get_net_status(void *arg)
{
    XLOGD_INFO("");

    if (!is_running(atomic_running_)) {
        XLOGD_ERROR("IARM Call received when IARM component in stopped/terminated state");
        return(IARM_RESULT_INVALID_STATE);
    }

    ctrlm_main_iarm_call_json_t *call_data = static_cast<ctrlm_main_iarm_call_json_t *>(arg);

    if (!call_data || call_data->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("NULL parameter");
        return(IARM_RESULT_INVALID_PARAM);
    }

    json_t *payload = json_loads(call_data->payload, JSON_DECODE_ANY, NULL);
    json_config config(payload);

    if (!payload || !config.current_object_get()) {
        XLOGD_ERROR("Bad payload from call data");
        return(IARM_RESULT_INVALID_PARAM);
    }

    int net_type = 0;
    if(!config.config_value_get(NET_TYPE, net_type)) {
        XLOGD_ERROR("Missing %s parameter", NET_TYPE);
        return(IARM_RESULT_INVALID_PARAM);
    }

    std::shared_ptr<ctrlm_rcp_ipc_net_status_t> params = std::make_shared<ctrlm_rcp_ipc_net_status_t>();
    params->set_net_id(ctrlm_network_id_get(static_cast<ctrlm_network_type_t>(net_type)));

    sync_send_netw_handler_to_main_queue_new<ctrlm_rcp_ipc_net_status_t,
                                             ctrlm_main_queue_msg_get_rcu_status_t>
                                            (params,
                                            (ctrlm_msg_handler_network_t)&ctrlm_obj_network_t::req_process_get_rcu_status);

    json_t *ret = json_object();
    int err = 0;

    err |= json_object_set_new_nocheck(ret, SUCCESS, json_boolean(params->get_result()));
    err |= json_object_set_new_nocheck(ret, STATUS,  params->to_json());

    if (err) {
        XLOGD_ERROR("JSON object set error");
        json_decref(ret);
        return(IARM_RESULT_INVALID_STATE);
    }

    if (!ctrlm_json_to_iarm_call_data_result(ret, call_data)) {
        json_decref(ret);
        return(IARM_RESULT_INVALID_STATE);
    }

    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_rcp_ipc_iarm_thunder_t::get_last_keypress(void *arg)
{
    XLOGD_INFO("");

    if (!is_running(atomic_running_)) {
        XLOGD_ERROR("IARM Call received when IARM component in stopped/terminated state");
        return(IARM_RESULT_INVALID_STATE);
    }

    ctrlm_main_iarm_call_json_t *call_data = static_cast<ctrlm_main_iarm_call_json_t *>(arg);

    if (!call_data || call_data->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("NULL parameter");
        return(IARM_RESULT_INVALID_PARAM);
    }

    json_t *payload = json_loads(call_data->payload, JSON_DECODE_ANY, NULL);
    json_config config(payload);

    if (!payload || !config.current_object_get()) {
        XLOGD_ERROR("Bad payload from call data");
        return(IARM_RESULT_INVALID_PARAM);
    }

    int net_type = 0;
    if(!config.config_value_get(NET_TYPE, net_type)) {
        XLOGD_ERROR("Missing %s parameter", NET_TYPE);
        return(IARM_RESULT_INVALID_PARAM);
    }

    ctrlm_main_iarm_call_last_key_info_t params = {};
    params.network_id = ctrlm_network_id_get(static_cast<ctrlm_network_type_t>(net_type));

    sync_send_netw_handler_to_main_queue<ctrlm_main_iarm_call_last_key_info_t *,
                                         ctrlm_main_queue_msg_get_last_keypress_t>
                                        (&params,
                                        (ctrlm_msg_handler_network_t)&ctrlm_obj_network_t::req_process_get_last_keypress);

    json_t *ret = json_object();
    int err = 0;

    err |= json_object_set_new_nocheck(ret, CONTROLLER_ID,        json_integer(params.controller_id));
    err |= json_object_set_new_nocheck(ret, TIMESTAMP,            json_integer(params.timestamp));
    err |= json_object_set_new_nocheck(ret, SOURCE_NAME,          json_string(params.source_name));
    err |= json_object_set_new_nocheck(ret, SOURCE_TYPE,          json_string((params.source_type == IARM_BUS_IRMGR_KEYSRC_RF) ? "RF" : "IR"));
    err |= json_object_set_new_nocheck(ret, SOURCE_KEY_CODE,      json_integer(params.source_key_code));
    err |= json_object_set_new_nocheck(ret, SCREENBIND_MODE,      json_boolean(params.is_screen_bind_mode));
    err |= json_object_set_new_nocheck(ret, REMOTE_KEYPAD_CONFIG, json_integer(params.remote_keypad_config));
    err |= json_object_set_new_nocheck(ret, SUCCESS,              json_boolean(params.result == CTRLM_IARM_CALL_RESULT_SUCCESS));

    if (err) {
        XLOGD_ERROR("JSON object set error");
        json_decref(ret);
        return(IARM_RESULT_INVALID_STATE);
    }

    if (!ctrlm_json_to_iarm_call_data_result(ret, call_data)) {
        json_decref(ret);
        return(IARM_RESULT_INVALID_STATE);
    }

    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_rcp_ipc_iarm_thunder_t::find_my_remote(void *arg)
{
    XLOGD_INFO("");

    if (!is_running(atomic_running_)) {
        XLOGD_ERROR("IARM Call received when IARM component in stopped/terminated state");
        return(IARM_RESULT_INVALID_STATE);
    }

    ctrlm_main_iarm_call_json_t *call_data = static_cast<ctrlm_main_iarm_call_json_t *>(arg);

    if (!call_data || call_data->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("NULL parameter");
        return(IARM_RESULT_INVALID_PARAM);
    }

    json_t *payload = json_loads(call_data->payload, JSON_DECODE_ANY, NULL);
    json_config config(payload);

    if (!payload || !config.current_object_get()) {
        XLOGD_ERROR("Bad payload from call data");
        return(IARM_RESULT_INVALID_PARAM);
    }

    int net_type = 0;
    if(!config.config_value_get(NET_TYPE, net_type)) {
        XLOGD_ERROR("Missing %s parameter", NET_TYPE);
        return(IARM_RESULT_INVALID_PARAM);
    }

    std::string level;
    if(!config.config_value_get(LEVEL, level)) {
        XLOGD_ERROR("Missing %s parameter", LEVEL);
        return(IARM_RESULT_INVALID_PARAM);
    }

    ctrlm_iarm_call_FindMyRemote_params_t params = {};
    params.network_id = ctrlm_network_id_get(static_cast<ctrlm_network_type_t>(net_type));
    params.level      = ctrlm_utils_str_to_fmr_level(level);

    sync_send_netw_handler_to_main_queue<ctrlm_iarm_call_FindMyRemote_params_t *,
                                         ctrlm_main_queue_msg_find_my_remote_t>
                                        (&params,
                                        (ctrlm_msg_handler_network_t)&ctrlm_obj_network_t::req_process_find_my_remote);

    json_t *ret = json_object();
    int err = 0;

    err |= json_object_set_new_nocheck(ret, SUCCESS, json_boolean(params.result == CTRLM_IARM_CALL_RESULT_SUCCESS));

    if (err) {
        XLOGD_ERROR("JSON object set error");
        json_decref(ret);
        return(IARM_RESULT_INVALID_STATE);
    }

    if (!ctrlm_json_to_iarm_call_data_result(ret, call_data)) {
        json_decref(ret);
        return(IARM_RESULT_INVALID_STATE);
    }

    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_rcp_ipc_iarm_thunder_t::factory_reset(void *arg)
{
    XLOGD_INFO("");

    if (!is_running(atomic_running_)) {
        XLOGD_ERROR("IARM Call received when IARM component in stopped/terminated state");
        return(IARM_RESULT_INVALID_STATE);
    }

    ctrlm_main_iarm_call_json_t *call_data = static_cast<ctrlm_main_iarm_call_json_t *>(arg);

    if (!call_data || call_data->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("NULL parameter");
        return(IARM_RESULT_INVALID_PARAM);
    }

    ctrlm_main_iarm_call_factory_reset_t factory_reset = {};
    factory_reset.network_id = CTRLM_MAIN_NETWORK_ID_ALL;

    json_t *ret = json_object();
    int err = 0;

    err |= json_object_set_new_nocheck(ret, SUCCESS, json_boolean(ctrlm_main_iarm_call_factory_reset(&factory_reset)));

    if (err) {
        XLOGD_ERROR("JSON object set error");
        json_decref(ret);
        return (IARM_RESULT_INVALID_STATE);
    }

    if (!ctrlm_json_to_iarm_call_data_result(ret, call_data)) {
        json_decref(ret);
        return(IARM_RESULT_INVALID_STATE);
    }

    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_rcp_ipc_iarm_thunder_t::write_rcu_wakeup_config(void *arg)
{
    XLOGD_INFO("");

    if (!is_running(atomic_running_)) {
        XLOGD_ERROR("IARM Call received when IARM component in stopped/terminated state");
        return(IARM_RESULT_INVALID_STATE);
    }

   ctrlm_main_iarm_call_json_t *call_data = static_cast<ctrlm_main_iarm_call_json_t *>(arg);

   if (!call_data || call_data->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("NULL parameter");
        return(IARM_RESULT_INVALID_PARAM);
   }

   json_t *payload = json_loads(call_data->payload, JSON_DECODE_ANY, NULL);
   json_config config(payload);

   if (!payload || !config.current_object_get()) {
        XLOGD_ERROR("Bad payload from call data");
        return(IARM_RESULT_INVALID_PARAM);
   }

   int net_type = 0;
   if(!config.config_value_get(NET_TYPE, net_type)) {
        XLOGD_ERROR("Missing %s parameter", NET_TYPE);
        return(IARM_RESULT_INVALID_PARAM);
   }

   std::string wakeup_config;
   if(!config.config_value_get(WAKEUP_CONFIG, wakeup_config)) {
        XLOGD_ERROR("Missing %s parameter", WAKEUP_CONFIG);
        return(IARM_RESULT_INVALID_PARAM);
   }

   std::string custom_keys;
   if (ctrlm_utils_str_to_wakeup_config(wakeup_config) == CTRLM_RCU_WAKEUP_CONFIG_CUSTOM) {
       if(!config.config_value_get(CUSTOM_KEYS, custom_keys)) {
           XLOGD_ERROR("Missing %s parameter", CUSTOM_KEYS);
           return(IARM_RESULT_INVALID_PARAM);
       }
   }

   ctrlm_iarm_call_WriteRcuWakeupConfig_params_t params = {};
   params.network_id     = ctrlm_network_id_get(static_cast<ctrlm_network_type_t>(net_type));
   params.config         = ctrlm_utils_str_to_wakeup_config(wakeup_config);
   params.customListSize = ctrlm_utils_custom_key_str_to_array(custom_keys, params.customList);

   sync_send_netw_handler_to_main_queue<ctrlm_iarm_call_WriteRcuWakeupConfig_params_t *,
                                        ctrlm_main_queue_msg_write_advertising_config_t>
                                        (&params,
                                        static_cast<ctrlm_msg_handler_network_t>(&ctrlm_obj_network_t::req_process_write_rcu_wakeup_config));

   json_t *ret = json_object();
   int err = 0;

   err |= json_object_set_new_nocheck(ret, SUCCESS, json_boolean(params.result == CTRLM_IARM_CALL_RESULT_SUCCESS));
   if (err) {
       XLOGD_ERROR("JSON object set error");
       json_decref(ret);
       return(IARM_RESULT_INVALID_STATE);
   }

   if (!ctrlm_json_to_iarm_call_data_result(ret, call_data)) {
       json_decref(ret);
       return(IARM_RESULT_INVALID_STATE);
   }

   return(IARM_RESULT_SUCCESS);
}
