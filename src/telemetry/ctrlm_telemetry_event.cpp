#include "ctrlm_telemetry_event.h"
#include "ctrlm_log.h"

template <>
bool ctrlm_telemetry_event_t<int>::event() const {
    XLOGD_TELEMETRY("telemetry event <%s, %d>", this->marker.c_str(), this->value);
    return(t2_event_d((char *)this->marker.c_str(), this->value) == T2ERROR_SUCCESS);
}

template <>
bool ctrlm_telemetry_event_t<double>::event() const {
    XLOGD_TELEMETRY("telemetry event <%s, %f>", this->marker.c_str(), this->value);
    return(t2_event_f((char *)this->marker.c_str(), this->value) == T2ERROR_SUCCESS);
}

template <>
bool ctrlm_telemetry_event_t<std::string>::event() const {
    XLOGD_TELEMETRY("telemetry event <%s, %s>", this->marker.c_str(), this->value.c_str());
    return(t2_event_s((char *)this->marker.c_str(), (char *)this->value.c_str()) == T2ERROR_SUCCESS);
}
