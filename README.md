# Arbolito de Navidad 🎄 (Qt6 + DTK6)

Arbolito flotante, transparente y animado para el escritorio de Deepin.
Hecho por la comunidad [Deepin en Español](https://deepinenespañol.org/).

![Los siete modelos de árbol](docs/capturas/modelos.png)

## Descargar

Los paquetes `.deb` (amd64, arm64, riscv64, loong64) y `.uab` (linyaps) están en
[Releases](https://github.com/deepin-espanol/arbolito-navidad/releases).
Las versiones usan la fecha de compilación: `año.mes.día` (p. ej. `v2026.12.12`).

```bash
sudo apt install ./arbolito-navidad_*_amd64.deb
```

## Compilar y ejecutar

Dependencias (Deepin 25): `cmake qt6-base-dev qt6-svg-dev qt6-multimedia-dev qt6-tools-dev
qt6-l10n-tools libdtk6widget-dev`.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/arbolito-navidad
```

Instalar (opcional): `sudo cmake --install build`

Pruebas: `ctest --test-dir build --output-on-failure` (también se ejecutan al crear el `.deb`).

## Uso

| Acción | Resultado |
|---|---|
| Arrastrar | Mover el arbolito (se sacude y se le cae la nieve) |
| Clic | Lluvia de destellos + el árbol se sacude |
| Clic en un regalo | Se abre con una sorpresa: confeti, un mensaje, el mapache o fuegos artificiales |
| Doble clic | Abrir "Personaliza tu arbolito" |
| Rueda del ratón | Cambiar tamaño |
| Clic derecho / icono de bandeja | Menú rápido (luces, nieve, música, fuegos artificiales, compartir, salir) |

## Personalizable

**7 modelos de árbol**: Pino clásico, Abeto alto, Espiral de luces (gira), Nevado, Pixel art,
Deepin (punta con el logo y el mapache al pie) y Realista (abeto generado rama por rama).
**Cada modelo guarda su propia decoración**: lo que cambies en uno no afecta a los demás,
y "Restablecer este árbol" lo vuelve a su decoración de fábrica.

- Temas rápidos: Clásico, Nevado, Rosa, Noche azul, Dorado
- Colores del árbol, tronco, punta, guirnalda, regalos y mensaje
- Punta: estrella o logo de Deepin; nieve en las ramas y en el suelo; mapache de Deepin al pie
- Opciones propias: velocidad de giro (Espiral), tamaño del píxel (Pixel), densidad de ramas (Realista)
- Luces: multicolor / cálidas / frías / un solo color, cantidad y velocidad de parpadeo
- **Bolas**: logo de Deepin + mapache de Deepin + clásicas (por defecto), solo logo, solo mapache,
  clásicas (multicolor o de un color) o **tu propia imagen** (foto, logo…); cantidad y tamaño
- Guirnalda, regalos, estrella (activables)
- **Nieve**: solo en el arbolito, **en toda la pantalla** o en ambos, y su cantidad.
  La nieve de pantalla no bloquea los clics y sale en todos los monitores.
- Mensaje propio y cuenta regresiva: Navidad, Año Nuevo y Día de Reyes
- Tamaño, opacidad, siempre encima, bloquear posición e **iniciar con el sistema**

![Personaliza tu arbolito](docs/capturas/ajustes.png)

## Fiestas

![Año Nuevo, Día de Reyes y un regalo abierto](docs/capturas/fiestas.png)

- **Año Nuevo**: en el último minuto del año cuenta los segundos y a medianoche hay
  fuegos artificiales en toda la pantalla; el 1 de enero siguen detrás del árbol.
  También se pueden lanzar cuando quieras desde el menú.
- **Día de Reyes**: del 2 al 6 de enero la estrella es la de Belén, con su cola, y al pie
  aparecen las coronas de los tres Reyes Magos.
- **Calendario de adviento** (opcional): en diciembre aparece una bola nueva cada día
  hasta Nochebuena; la de hoy brilla.
- **Caja de música** (opcional): Noche de paz, Jingle Bells y Les deseamos feliz Navidad,
  sintetizados al momento (no hay archivos de audio), con volumen.
- **Guardar el arbolito**: pasado el Día de Reyes ofrece guardarlo hasta el 1 de diciembre;
  al iniciar la sesión no sale hasta entonces (si lo abres a mano, vuelve a salir).

Todo esto se activa o desactiva en la pestaña **Fiestas**. Para ver cómo se ve otra fecha:
`ARBOLITO_FECHA=2026-12-31T23:59:30 arbolito-navidad`.

## Compartir

- **Postal**: guarda el arbolito tal como lo decoraste sobre un paisaje nevado, en PNG.
- **Exportar / importar decoración**: un archivo `.json` con la decoración del modelo actual
  (si usas una imagen propia en las bolas, va dentro del archivo).

<img src="docs/capturas/postal.png" alt="Postal" width="360">

## Idiomas

Español (original), inglés, chino simplificado, portugués, italiano y francés, en la interfaz y
en el lanzador (`.desktop`). Las traducciones están en `translations/*.ts`; para actualizarlas
tras cambiar textos:

```bash
cd translations && lupdate -source-language es -no-obsolete ../src \
    -ts arbolito-navidad_en.ts arbolito-navidad_zh_CN.ts arbolito-navidad_pt.ts \
        arbolito-navidad_it.ts arbolito-navidad_fr.ts
```

(`arbolito-navidad_es.ts` queda vacío a propósito: el español es el idioma original.)

Si el idioma del sistema no está traducido, se usa el inglés.

La configuración se guarda en `~/.config/navidad/arbolito-navidad.conf`.

**Wayland (Treeland)**: funciona con fondo transparente, nieve y fuegos en pantalla; lo que no
se puede es recordar la posición, porque Treeland coloca la ventana en el centro.

El logo se toma del tema de iconos del sistema (`bloom-classic/.../deepin-launcher.svg`); si falta, se
dibuja uno de respaldo. El mapache, con gorro de Santa y bufanda como el de Deepin en Español, se
dibuja a mano, así que no depende de ningún archivo del sistema.
