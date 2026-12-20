#include "pf_fs.h"

static pf_err file_read_at(void *ctx, uint32_t offset, void *buf, size_t n)
{
    pf_file_source *s = ctx;
    if (offset > s->size || n > s->size - offset) return PF_ERR_BAD_ARG;
    if (offset != s->pos) {
        pf_err err = s->fs->seek(s->fs->ctx, s->file, offset);
        if (err) return err;
        s->pos = offset;
    }
    size_t got = 0;
    pf_err err = s->fs->read(s->fs->ctx, s->file, buf, n, &got);
    s->pos += (uint32_t)got;
    if (err) return err;
    /* The folder says the file is longer than it is. */
    return got == n ? PF_OK : PF_ERR_IO;
}

pf_err pf_source_open_file(pf_file_source *state, pf_source *out, const pf_fs *fs, const char *path)
{
    pf_dirent st;
    pf_err err = fs->stat(fs->ctx, path, &st);
    if (err) return err;
    if (st.is_dir) return PF_ERR_NOT_FOUND;
    *state = (pf_file_source){ .fs = fs, .size = st.size };
    err = fs->open(fs->ctx, path, PF_OPEN_READ, &state->file);
    if (err) return err;
    *out = (pf_source){ .ctx = state, .size = st.size, .read_at = file_read_at };
    return PF_OK;
}

void pf_source_close_file(pf_file_source *state)
{
    if (state->file) state->fs->close(state->fs->ctx, state->file);
    state->file = NULL;
}
