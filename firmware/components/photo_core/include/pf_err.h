/* Result codes used by every part of the photo core. */
#pragma once

typedef enum {
    PF_OK = 0,
    PF_ERR_BAD_ARG,       /* the caller made a mistake */
    PF_ERR_NO_MEMORY,
    PF_ERR_IO,            /* the card, or the chip's own storage, could not be read or written */
    PF_ERR_NOT_FOUND,
    PF_ERR_EXISTS,
    PF_ERR_CARD_FULL,
    PF_ERR_INCOMPLETE,    /* fewer bytes arrived than announced */
    PF_ERR_NOT_SHOWABLE,  /* the file is not a photo this frame can show */
    PF_ERR_TOO_LARGE,
    PF_ERR_STOPPED,       /* given up because the caller asked for it */
    /* encrypted items, interfaces.md section 5 */
    PF_ERR_TOO_SHORT,
    PF_ERR_BAD_VERSION,
    PF_ERR_AUTH,          /* wrong key or changed bytes, these cannot be told apart */
    PF_ERR_BAD_FORMAT,    /* decrypted fine, but the content is not laid out as agreed */
} pf_err;

/* Short text such as "card_full", the same style as the codes in the web API. */
const char *pf_err_name(pf_err err);
