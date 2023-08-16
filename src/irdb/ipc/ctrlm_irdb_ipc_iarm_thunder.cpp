/*
 * If not stated otherwise in this file or this component's license file the
 * following copyright and licenses apply:
 *
 * Copyright 2014 RDK Management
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

#include "ctrlm_irdb_ipc_iarm_thunder.h"
#include "libIBus.h"
#include <iostream>
#include "ctrlm_ipc.h"
#include "ctrlm.h"
#include "ctrlm_log.h"
#include "jansson.h"

template<typename T>
static void json_to_iarm_response(const char *function, json_t **obj, T iarm);

ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_ipc_iarm_thunder_t() : ctrlm_irdb_ipc_t() {
    XLOGD_INFO("");
}

ctrlm_irdb_ipc_iarm_thunder_t::~ctrlm_irdb_ipc_iarm_thunder_t() {
    XLOGD_INFO("");
}

bool ctrlm_irdb_ipc_iarm_thunder_t::register_ipc() const {
    bool ret = true;

    if(!this->register_iarm_call(CTRLM_MAIN_IARM_CALL_IR_MANUFACTURERS, get_manufacturers)) ret = false;
    if(!this->register_iarm_call(CTRLM_MAIN_IARM_CALL_IR_MODELS, get_models)) ret = false;
    if(!this->register_iarm_call(CTRLM_MAIN_IARM_CALL_IR_CODES, get_ir_codes_by_names)) ret = false;
    if(!this->register_iarm_call(CTRLM_MAIN_IARM_CALL_IR_AUTO_LOOKUP, get_ir_codes_by_auto_lookup)) ret = false;
    if(!this->register_iarm_call(CTRLM_MAIN_IARM_CALL_IR_SET_CODE, set_ir_codes_by_name)) ret = false;
    if(!this->register_iarm_call(CTRLM_MAIN_IARM_CALL_IR_CLEAR_CODE, clear_ir_codes)) ret = false;
    if(!this->register_iarm_call(CTRLM_MAIN_IARM_CALL_IR_INITIALIZE, initialize_irdb)) ret = false;

    return(ret);
}

void ctrlm_irdb_ipc_iarm_thunder_t::deregister_ipc() const {

}

bool ctrlm_irdb_ipc_iarm_thunder_t::register_iarm_call(const char *call, IARM_BusCall_t handler) const {
    bool ret = true;
    IARM_Result_t rc;

    XLOGD_INFO("Registering for %s", call);
    rc = IARM_Bus_RegisterCall(call, handler);
    if(rc != IARM_RESULT_SUCCESS) {
        XLOGD_ERROR("Failed to register for %s", call);
        ret = false;
    }
    return(ret);
}

ctrlm_irdb_dev_type_t ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_dev_type_from_iarm(ctrlm_ir_device_type_t dev_type) {
    switch(dev_type) {
        case CTRLM_IR_DEVICE_TV:  return(CTRLM_IRDB_DEV_TYPE_TV);
        case CTRLM_IR_DEVICE_AMP: return(CTRLM_IRDB_DEV_TYPE_AVR);
        default: break;
    }
    return(CTRLM_IRDB_DEV_TYPE_INVALID);
}

const char *ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_dev_type_str(ctrlm_irdb_dev_type_t dev_type) {
    switch(dev_type) {
        case CTRLM_IRDB_DEV_TYPE_TV:  return("TV");
        case CTRLM_IRDB_DEV_TYPE_AVR: return("AMP");
        default: break;
    }
    return("INVALID");
}

IARM_Result_t ctrlm_irdb_ipc_iarm_thunder_t::get_manufacturers(void *arg) {
    XLOGD_INFO("");
    ctrlm_iarm_call_IRManufacturers_params_t *params = (ctrlm_iarm_call_IRManufacturers_params_t *)arg;
    json_t *ret = json_object();
    ctrlm_irdb_t *irdb = ctrlm_main_irdb_get();

    bool success                   = false;
    ctrlm_irdb_dev_type_t dev_type = CTRLM_IRDB_DEV_TYPE_INVALID;
    json_t *manufacturers          = NULL;

    if(params == NULL || params->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("Invalid parameters");
        return(IARM_RESULT_INVALID_PARAM);
    }

    dev_type = ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_dev_type_from_iarm(params->type);
    if(dev_type != CTRLM_IRDB_DEV_TYPE_INVALID) {
        success = true;
    }

    if(irdb && success) {
        if(!irdb->get_initialized()) {
            XLOGD_WARN("IRDB is not initialized");
            success = false;
        } else {
            manufacturers = json_array();
            ctrlm_irdb_manufacturer_list_t mans;
            if(irdb->get_manufacturers(mans, dev_type, params->manufacturer) == false ) {
               XLOGD_ERROR("Failed getting manufacturers");
               success = false;
            } else {
               for(const auto &itr : mans) {
                   json_array_append_new(manufacturers, json_string(itr.c_str()));
               }
            }
        }
    }

    // Assemble the return
    json_object_set_new(ret, "success", json_boolean(success));
    if(success) {
        json_object_set_new(ret, "avDevType", json_string(ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_dev_type_str(dev_type)));
        json_object_set_new(ret, "manufacturers", (manufacturers != NULL ? manufacturers : json_null()));
    }
    json_to_iarm_response(__FUNCTION__, &ret, params);
    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_irdb_ipc_iarm_thunder_t::get_models(void *arg) {
    XLOGD_INFO("");
    ctrlm_iarm_call_IRModels_params_t *params = (ctrlm_iarm_call_IRModels_params_t *)arg;
    json_t *ret = json_object();
    ctrlm_irdb_t *irdb = ctrlm_main_irdb_get();

    bool success                   = false;
    ctrlm_irdb_dev_type_t dev_type = CTRLM_IRDB_DEV_TYPE_INVALID;
    json_t *models                 = NULL;

    if(params == NULL || params->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("Invalid parameters");
        return(IARM_RESULT_INVALID_PARAM);
    }

    dev_type = ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_dev_type_from_iarm(params->type);
    if(dev_type != CTRLM_IRDB_DEV_TYPE_INVALID) {
        success = true;
    }

    if(irdb && success) {
        if(!irdb->get_initialized()) {
            XLOGD_WARN("IRDB is not initialized");
            success = false;
        } else {
            models = json_array();
            ctrlm_irdb_model_list_t mods;
            if(irdb->get_models(mods, dev_type, params->manufacturer, params->model) == false ) {
               XLOGD_ERROR("Failed getting models");
               success = false;
            } else {
               for(const auto &itr : mods) {
                   json_array_append_new(models, json_string(itr.c_str()));
               }
            }
        }
    }

    // Assemble the return
    json_object_set_new(ret, "success", json_boolean(success));
    if(success) {
        json_object_set_new(ret, "avDevType", json_string(ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_dev_type_str(dev_type)));
        json_object_set_new(ret, "manufacturer", json_string(params->manufacturer));
        json_object_set_new(ret, "models", (models != NULL ? models : json_null()));

    }
    json_to_iarm_response(__FUNCTION__, &ret, params);
    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_irdb_ipc_iarm_thunder_t::get_ir_codes_by_auto_lookup(void *arg) {
    XLOGD_INFO("");
    ctrlm_iarm_call_IRAutoLookup_params_t *params = (ctrlm_iarm_call_IRAutoLookup_params_t *)arg;
    json_t *ret = json_object();
    ctrlm_irdb_t *irdb = ctrlm_main_irdb_get();

    bool success = false;
    json_t *tv_man, *tv_model, *tv_codes = NULL;
    json_t *avr_man, *avr_model, *avr_codes = NULL;

    if(params == NULL || params->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("Invalid parameters");
        return(IARM_RESULT_INVALID_PARAM);
    }

    if(irdb) {
        if(!irdb->get_initialized()) {
            XLOGD_WARN("IRDB is not initialized");
            success = false;
        } else {
            if(irdb->can_get_ir_codes_by_autolookup()) {
                ctrlm_irdb_autolookup_ranked_list_by_type_t cd_map;
                if(irdb->get_ir_codes_by_autolookup(cd_map) == false) {
                    XLOGD_ERROR("Failed getting codes");
                    success = false;
                } else {
                    if(cd_map.count(CTRLM_IRDB_DEV_TYPE_TV) > 0) {
                        // First entry in the list is the highest ranked code, so use the manufacturer and model from that entry
                        tv_man   = json_string(cd_map[CTRLM_IRDB_DEV_TYPE_TV].front().man.c_str());
                        tv_model = json_string(cd_map[CTRLM_IRDB_DEV_TYPE_TV].front().model.c_str());
                        tv_codes = json_array();
                        for (auto entry : cd_map[CTRLM_IRDB_DEV_TYPE_TV]) {
                            json_array_append_new(tv_codes, json_string(entry.id.c_str()));
                        }
                        json_object_set_new(ret, "tvManufacturer", tv_man);
                        json_object_set_new(ret, "tvModel", tv_model);
                        json_object_set_new(ret, "tvCodes", tv_codes);
                    }
                    if(cd_map.count(CTRLM_IRDB_DEV_TYPE_AVR) > 0) {
                        // First entry in the list is the highest ranked code, so use the manufacturer and model from that entry
                        avr_man   = json_string(cd_map[CTRLM_IRDB_DEV_TYPE_AVR].front().man.c_str());
                        avr_model = json_string(cd_map[CTRLM_IRDB_DEV_TYPE_AVR].front().model.c_str());
                        avr_codes = json_array();
                        for (auto entry : cd_map[CTRLM_IRDB_DEV_TYPE_AVR]) {
                            json_array_append_new(avr_codes, json_string(entry.id.c_str()));
                        }
                        json_object_set_new(ret, "avrManufacturer", avr_man);
                        json_object_set_new(ret, "avrModel", avr_model);
                        json_object_set_new(ret, "avrCodes", avr_codes);
                    }
                    success = true;
                }
            } else {
                XLOGD_WARN("IRDB doesn't support get_ir_codes_by_autolookup");
            }
        }
    }

    // Assemble the return
    json_object_set_new(ret, "success", json_boolean(success));
    json_to_iarm_response(__FUNCTION__, &ret, params);
    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_irdb_ipc_iarm_thunder_t::get_ir_codes_by_names(void *arg) {
    XLOGD_INFO("");
    ctrlm_iarm_call_IRCodes_params_t *params = (ctrlm_iarm_call_IRCodes_params_t *)arg;
    json_t *ret = json_object();
    ctrlm_irdb_t *irdb = ctrlm_main_irdb_get();

    bool success                   = false;
    ctrlm_irdb_dev_type_t dev_type = CTRLM_IRDB_DEV_TYPE_INVALID;
    json_t *codes                  = NULL;

    if(params == NULL || params->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("Invalid parameters");
        return(IARM_RESULT_INVALID_PARAM);
    }

    dev_type = ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_dev_type_from_iarm(params->type);
    if(dev_type != CTRLM_IRDB_DEV_TYPE_INVALID) {
        success = true;
    }

    if(irdb && success) {
        if(!irdb->get_initialized()) {
            XLOGD_WARN("IRDB is not initialized");
            success = false;
        } else {
            codes = json_array();
            ctrlm_irdb_ir_entry_id_list_t cds;
            if(irdb->get_ir_codes_by_names(cds, dev_type, params->manufacturer, params->model) == false) {
               XLOGD_ERROR("Failed getting codes");
               success = false;
            } else {
               for(const auto &itr : cds) {
                    json_array_append_new(codes, json_string(itr.c_str()));
               }
            }
        }
    }

    // Assemble the return
    json_object_set_new(ret, "success", json_boolean(success));
    if(success) {
        json_object_set_new(ret, "avDevType", json_string(ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_dev_type_str(dev_type)));
        json_object_set_new(ret, "manufacturer", json_string(params->manufacturer));
        json_object_set_new(ret, "model", json_string(params->model));
        json_object_set_new(ret, "codes", (codes != NULL ? codes : json_null()));
    }
    json_to_iarm_response(__FUNCTION__, &ret, params);
    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_irdb_ipc_iarm_thunder_t::set_ir_codes_by_name(void *arg) {
    XLOGD_INFO("");
    ctrlm_iarm_call_IRSetCode_params_t *params = (ctrlm_iarm_call_IRSetCode_params_t *)arg;
    json_t *ret = json_object();
    ctrlm_irdb_t *irdb = ctrlm_main_irdb_get();

    bool success                   = false;
    ctrlm_irdb_dev_type_t dev_type = CTRLM_IRDB_DEV_TYPE_INVALID;

    if(params == NULL || params->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("Invalid parameters");
        return(IARM_RESULT_INVALID_PARAM);
    }

    dev_type = ctrlm_irdb_ipc_iarm_thunder_t::ctrlm_irdb_dev_type_from_iarm(params->type);
    if(dev_type != CTRLM_IRDB_DEV_TYPE_INVALID) {
        success = true;
    }

    if(irdb && success) {
        if(!irdb->get_initialized()) {
            XLOGD_WARN("IRDB is not initialized");
            success = false;
        } else {
            success = irdb->set_ir_codes_by_name(params->network_id, params->controller_id, dev_type, params->code);
        }
    }

    // Assemble the return
    json_object_set_new(ret, "success", json_boolean(success));
    json_to_iarm_response(__FUNCTION__, &ret, params);
    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_irdb_ipc_iarm_thunder_t::clear_ir_codes(void *arg) {
    XLOGD_INFO("");
    ctrlm_iarm_call_IRClear_params_t *params = (ctrlm_iarm_call_IRClear_params_t *)arg;
    json_t *ret = json_object();
    ctrlm_irdb_t *irdb = ctrlm_main_irdb_get();

    bool success                   = false;

    if(params == NULL || params->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("Invalid parameters");
        return(IARM_RESULT_INVALID_PARAM);
    }

    if(irdb) {
        if(!irdb->get_initialized()) {
            XLOGD_WARN("IRDB is not initialized");
            success = false;
        } else {
            success = irdb->clear_ir_codes(params->network_id, params->controller_id);
        }
    }

    // Assemble the return
    json_object_set_new(ret, "success", json_boolean(success));
    json_to_iarm_response(__FUNCTION__, &ret, params);
    return(IARM_RESULT_SUCCESS);
}

IARM_Result_t ctrlm_irdb_ipc_iarm_thunder_t::initialize_irdb(void *arg) {
    XLOGD_INFO("");
    ctrlm_iarm_call_initialize_irdb_params_t *params = (ctrlm_iarm_call_initialize_irdb_params_t *)arg;
    json_t *ret        = json_object();
    ctrlm_irdb_t *irdb = ctrlm_main_irdb_get();
    bool success       = false;

    if(params == NULL || params->api_revision != CTRLM_MAIN_IARM_BUS_API_REVISION) {
        XLOGD_ERROR("Invalid parameters");
        return(IARM_RESULT_INVALID_PARAM);
    }

    if(irdb) {
        success = irdb->initialize_irdb();
    }

    // Assemble the return
    json_object_set_new(ret, "success", json_boolean(success));
    json_to_iarm_response(__FUNCTION__, &ret, params);
    return(IARM_RESULT_SUCCESS);
}

template<typename T>
void json_to_iarm_response(const char *function, json_t **obj, T iarm) {
    if(function != NULL && obj != NULL && *obj != NULL && iarm != NULL) {
        char *ret_str = json_dumps(*obj, JSON_COMPACT);
        if(ret_str) {
            if(strlen(ret_str) >= sizeof(iarm->response)) {
                XLOGD_WARN("%s JSON String is longer than the result!", function);
            }

            snprintf(iarm->response, sizeof(iarm->response), "%s", ret_str);
            iarm->result = CTRLM_IARM_CALL_RESULT_SUCCESS;
            
            if(ret_str) {
                free(ret_str);
                ret_str = NULL;
            }
            if(*obj) {
                json_decref(*obj);
                *obj = NULL;
            }
        } else {
            XLOGD_ERROR("%s failed to dump JSON to string", function);
        }
    } else {
        XLOGD_ERROR("%s passed NULL parameters", function);
    }
}
