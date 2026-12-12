#!/bin/sh
# Pone la versión del paquete (año.mes.día) en debian/changelog.
# Si la primera entrada ya tiene esa versión no cambia nada; si no, agrega
# una entrada nueva arriba para que el .deb salga con la fecha de compilación.
#
# Uso: .github/workflows/set-version.sh 2026.12.12
set -eu

version="$1"
changelog=debian/changelog
package=$(sed -n '1s/^\([^ ]*\) .*/\1/p' "$changelog")
current=$(sed -n '1s/^[^ ]* (\([^)]*\)).*/\1/p' "$changelog")
current=${current#*:}
current=${current%-*}

if [ "$current" != "$version" ]; then
    {
        printf '%s (%s-1) unstable; urgency=medium\n\n' "$package" "$version"
        printf '  * Compilación automática del %s.\n\n' "$version"
        printf ' -- Alvaro Samudio <alvarosamudio@protonmail.com>  %s\n\n' "$(date -R)"
        cat "$changelog"
    } > "$changelog.new"
    mv "$changelog.new" "$changelog"
fi

head -n 5 "$changelog"
