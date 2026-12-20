#!/bin/sh
# Looks for libjpeg-turbo and OpenSSL 3 or newer, and writes what it found to
# the file named in $1. Installs nothing.
#
# On an Apple chip the libraries may be there only for Intel programs. Those
# run as well, so that is tried second.
out=$1
work=$(mktemp -d) || exit 1
trap 'rm -rf "$work"' EXIT
cc=${CC:-cc}

cat > "$work/t.c" <<'C'
#include <stdio.h>
#include <jpeglib.h>
#include <openssl/evp.h>
#if OPENSSL_VERSION_NUMBER < 0x30000000L
#error "OpenSSL 3 or newer is needed"
#endif
#ifndef LIBJPEG_TURBO_VERSION_NUMBER
#error "libjpeg-turbo is needed, not another libjpeg"
#endif
int main(void) {
    struct jpeg_error_mgr e;
    return jpeg_std_error(&e) && EVP_MD_CTX_new() ? 0 : 1;
}
C

arches="native"
[ "$(uname -s)" = Darwin ] && arches="native x86_64"
for arch in $arches; do
    flag=""
    [ "$arch" = native ] || flag="-arch $arch"
    for jpeg in "$JPEG_PREFIX" /opt/homebrew/opt/jpeg-turbo /usr/local/opt/jpeg-turbo /usr/local /usr; do
        [ -n "$jpeg" ] && [ -f "$jpeg/include/jpeglib.h" ] || continue
        # Linked as a file where possible, so the memory test sees every allocation.
        for lib in "$jpeg/lib/libjpeg.a" "-L$jpeg/lib -ljpeg"; do
            for ssl in "$OPENSSL_PREFIX" /opt/homebrew/opt/openssl@3 /opt/homebrew/opt/openssl /usr/local/opt/openssl@3 /usr/local /usr; do
                [ -n "$ssl" ] && [ -f "$ssl/include/openssl/evp.h" ] || continue
                inc="-I$jpeg/include -I$ssl/include"
                crypto="-L$ssl/lib -lcrypto"
                # shellcheck disable=SC2086
                if $cc $flag $inc "$work/t.c" $lib $crypto -o "$work/t" 2>/dev/null && "$work/t" 2>/dev/null; then
                    {
                        echo "ARCH_FLAGS := $flag"
                        echo "LIB_CFLAGS := $inc"
                        echo "LIB_LDLIBS := $lib $crypto"
                    } > "$out"
                    echo "Using JPEG library in $jpeg and OpenSSL in $ssl ($arch)"
                    exit 0
                fi
            done
        done
    done
done
echo "The tests need libjpeg-turbo and OpenSSL 3 or newer." >&2
echo "With Homebrew: brew install jpeg-turbo openssl@3" >&2
echo "If they are somewhere else, set JPEG_PREFIX and OPENSSL_PREFIX." >&2
exit 1
