#pragma once
#include <c10/util/Logging.h>
#include <cstdint>
#include <string>
#include <iostream>
#include <sstream>
#include <libaiupti/aiupti_runtime_cbid.h>
#include "AiuptiProfilerMacros.h"

namespace KINETO_NAMESPACE{
    struct AiuptiActivityFilter{
        enum EventFlagCategory : uint32_t{
            compute_events = 1u << 0,
            cpu_link_events = 1u << 1,
            other_events = 1u << 2,
            all_events = compute_events | cpu_link_events | other_events        
        };
            // Labels one record by what it is: compute, link, or other        
        static uint32_t categoryOfRecord(
            const AIUpti_Activity* record){
        
                switch(record->kind){
                    case (uint8_t)AIUPTI_ACTIVITY_KIND_CMPT:
                        return compute_events;
                    case (uint8_t)AIUPTI_ACTIVITY_KIND_RUNTIME:
                        return categoryOfRuntimeCbid(
                            // we must cast before we can read cbid - we need to think about new CBID
                            reinterpret_cast<const AIUpti_ActivityAPI*>(record)->cbid);
                    default:
                        return other_events;
                }
            }       
        //our goal is to make our traces readable to so include CBID from runtime thread and the event link 
        static uint32_t categoryOfRuntimeCbid(uint8_t cbid) {
            switch (cbid) {
                case (uint8_t)AIUPTI_RUNTIME_TRACE_CBID_LAUNCH_CB:
                case (uint8_t)AIUPTI_RUNTIME_TRACE_CBID_LAUNCH_CB_CMPT:
                case (uint8_t)AIUPTI_RUNTIME_TRACE_CBID_LAUNCH_CMPT_STREAM:
                case (uint8_t)AIUPTI_RUNTIME_TRACE_CBID_LAUNCH_COMPUTE_STREAM:
                case (uint8_t)AIUPTI_RUNTIME_TRACE_CBID_SUBMIT_COMPUTE:
                case (uint8_t)AIUPTI_RUNTIME_TRACE_CBID_SCHEDULE_COMPUTE:
                case (uint8_t)AIUPTI_RUNTIME_TRACE_CBID_STREAM_COMPUTE:
                case (uint8_t)AIUPTI_RUNTIME_TRACE_CBID_STREAM_HOST_COMPUTE:
                    return compute_events;
                case (uint8_t)AIUPTI_RUNTIME_TRACE_CBID_SUBMIT_TO_HARDWARE:
                    return cpu_link_events;
                default:
                    return other_events;
            }
        }

        // Turns the env-var text into a mask - what the user wants. Only "compute" is supported for now.
        // Unset -> all events, silently. Set but empty/invalid -> all events, with a warning.
        // Partly invalid (e.g. "compute,typo") -> valid parts applied, unknown parts warned.
        static uint32_t parseEventFilter(const char* text){
            if (text == nullptr) return all_events;

            if (text[0] == '\0') {
                LOG(WARNING) << "SPYRE_FILTER_PROFILER_EVENTS is set but empty; "
                             << "defaulting to capturing all events (supported: compute)";
                return all_events;
            }

            std::istringstream stream{std::string(text)};
            std::string user_env_event_filter;
            std::string rejected;
            uint32_t mask = 0;

            while (std::getline(stream, user_env_event_filter, ',')) {
                if (user_env_event_filter == "compute"){
                    mask |= compute_events;
                    LOG(INFO) << "Successfully filtering on compute events";

                } else if (!user_env_event_filter.empty()) {
                    // Empty tokens (e.g. a trailing comma) are harmless; skip them quietly.
                    if (!rejected.empty()) rejected += ", ";
                    rejected += "'" + user_env_event_filter + "'";
                }
            }

            // Nothing valid (typo or only commas): capture everything.
            if (mask == 0) {
                LOG(WARNING) << "SPYRE_FILTER_PROFILER_EVENTS='" << text
                             << "' has no valid value"
                             << (rejected.empty() ? "" : " (unknown: " + rejected + ")")
                             << "; capturing all events (supported: compute)";
                return all_events;
            }

            // Some valid, some not: apply what we understood and say what was dropponceed.
            if (!rejected.empty()) {
                LOG(WARNING) << "SPYRE_FILTER_PROFILER_EVENTS: ignoring unknown value(s) "
                             << rejected << "; applying compute filter (supported: compute)";
            }

            // Keep the launch link so kernels still point to their CPU op.
            return mask | cpu_link_events;
        }

        static bool needsOtherKinds(uint32_t mask){
            return (mask & other_events) != 0;
            }
        
        
        };

} // namespace KINETO_NAMESPACE