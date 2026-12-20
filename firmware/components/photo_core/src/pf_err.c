#include "pf_err.h"

const char *pf_err_name(pf_err err)
{
    switch (err) {
    case PF_OK: return "ok";
    case PF_ERR_BAD_ARG: return "bad_argument";
    case PF_ERR_NO_MEMORY: return "no_memory";
    case PF_ERR_IO: return "card_error";
    case PF_ERR_NOT_FOUND: return "not_found";
    case PF_ERR_EXISTS: return "exists";
    case PF_ERR_CARD_FULL: return "card_full";
    case PF_ERR_INCOMPLETE: return "incomplete";
    case PF_ERR_NOT_SHOWABLE: return "not_showable";
    case PF_ERR_TOO_LARGE: return "too_large";
    case PF_ERR_STOPPED: return "stopped";
    case PF_ERR_TOO_SHORT: return "too_short";
    case PF_ERR_BAD_VERSION: return "bad_version";
    case PF_ERR_AUTH: return "auth_failed";
    case PF_ERR_BAD_FORMAT: return "bad_format";
    }
    return "unknown";
}
