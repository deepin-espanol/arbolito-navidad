#!/bin/sh
# Pone la versión del paquete (año.mes.día) en debian/changelog.
# Si la primera entrada ya tiene esa versión no cambia nada; si no, agrega
# una entrada nueva arriba para que el .deb salga con la fecha de compilación.
# La entrada lista los commits desde la release anterior (etiqueta v*), que
# son también las notas de la release en GitHub. Necesita el historial con
# las etiquetas (actions/checkout con fetch-depth: 0); sin él, pone una
# línea genérica.
#
# Uso: .github/workflows/set-version.sh 2026.12.12
set -eu

version="$1"
changelog=debian/changelog
package=$(sed -n '1s/^\([^ ]*\) .*/\1/p' "$changelog")
current=$(sed -n '1s/^[^ ]* (\([^)]*\)).*/\1/p' "$changelog")
current=${current#*:}
current=${current%-*}

# Commits desde la release anterior, como viñetas de changelog (máx. 76 columnas)
changes() {
    prev=$(git describe --tags --abbrev=0 --match 'v*' --exclude "v$version" HEAD 2>/dev/null || true)
    if [ -n "$prev" ]; then
        git log --no-merges --reverse --format='%s' "$prev..HEAD" 2>/dev/null |
            awk '{
                n = split($0, w, " "); line = "  *"
                for (i = 1; i <= n; i++) {
                    if (length(line) + 1 + length(w[i]) > 76) { print line; line = "   " }
                    line = line " " w[i]
                }
                print line
            }'
    fi
}

if [ "$current" != "$version" ]; then
    entries=$(changes)
    [ -n "$entries" ] || entries="  * Compilación automática del $version."
    {
        printf '%s (%s-1) unstable; urgency=medium\n\n' "$package" "$version"
        printf '%s\n\n' "$entries"
        printf ' -- Alvaro Samudio <alvarosamudio@protonmail.com>  %s\n\n' "$(date -R)"
        cat "$changelog"
    } > "$changelog.new"
    mv "$changelog.new" "$changelog"
fi

# La ficha de AppStream lleva la lista de versiones: agregar esta si falta
metainfo=data/org.deepinenespanol.arbolito-navidad.metainfo.xml
if [ -f "$metainfo" ] && ! grep -q "<release version=\"$version\"" "$metainfo"; then
    date=$(echo "$version" | cut -d. -f1-3 | tr . -)   # 2026.12.24.1 → 2026-12-24
    sed -i "s|^\(  *\)<releases>|&\n\1  <release version=\"$version\" date=\"$date\"/>|" "$metainfo"
fi

sed -n '1,/^ -- /p' "$changelog"
