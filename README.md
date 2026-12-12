# Arbolito de Navidad 🎄 (Qt6 + DTK6)

Arbolito flotante, transparente y animado para el escritorio de Deepin.

## Compilar y ejecutar

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/arbolito-navidad
```

Instalar (opcional): `sudo cmake --install build`

## Uso

| Acción | Resultado |
|---|---|
| Arrastrar | Mover el arbolito |
| Clic | Lluvia de destellos + el árbol se sacude |
| Doble clic | Abrir "Personaliza tu arbolito" |
| Rueda del ratón | Cambiar tamaño |
| Clic derecho / icono de bandeja | Menú rápido (luces, nieve, siempre encima, bloquear, salir) |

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
- Mensaje propio y cuenta regresiva hasta el 25 de diciembre
- Tamaño, opacidad, siempre encima, bloquear posición

La configuración se guarda en `~/.config/navidad/arbolito-navidad.conf`.

El logo se toma del tema de iconos del sistema (`bloom-classic/.../deepin-launcher.svg`) y el mapache
del fondo `/usr/share/wallpapers/deepin/deepin_raccoon.jpg`; si faltan, se dibuja un logo de respaldo.
