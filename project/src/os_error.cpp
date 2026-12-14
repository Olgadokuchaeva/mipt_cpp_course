#include "os_error.h"

#include <string>

namespace nano_edr {

OsErrorKind OsErrorKindOf(os_status status) {
    switch (status) {
        case OS_NO_SUCH_PROCESS:
            return OsErrorKind::kNoSuchProcess;
        case OS_NO_SUCH_FILE:
            return OsErrorKind::kNoSuchFile;
        case OS_PID_REUSED:
            return OsErrorKind::kPidReused;
        case OS_ACCESS_DENIED:
            return OsErrorKind::kAccessDenied;
        case OS_BUSY:
            return OsErrorKind::kBusy;
        case OS_INVALID_ARG:
            return OsErrorKind::kInvalidArg;
        case OS_CONFIG_ERROR:
            return OsErrorKind::kConfigError;
        case OS_UNSUPPORTED:
            return OsErrorKind::kUnsupported;
        case OS_NOT_STARTED:
            return OsErrorKind::kBadCall;
        case OS_ALREADY_STARTED:
            return OsErrorKind::kBadCall;
        case OS_STOPPED:
            return OsErrorKind::kBadCall;
        case OS_IO_ERROR:
            return OsErrorKind::kIoError;
        case OS_BUFFER_TOO_SMALL:
            return OsErrorKind::kIoError;
        default:
            return OsErrorKind::kUnknown;
    }
}

OsError MakeOsError(os_status status, std::string context) {
    OsError error;
    error.kind = OsErrorKindOf(status);
    error.text = os_status_str(status);
    error.context = std::move(context);
    return error;
}

std::string OsError::Message() const {
    if (context.empty()) {
        return text;
    }
    return context + ": " + text;
}

const char* OutcomeText(const std::expected<void, OsError>& result) {
    if (result) {
        return "OS_OK";
    }
    return result.error().text;
}

}  // namespace nano_edr