# pico-vectrex

[In English](README.md)

La GCE Vectrex en un RP2350, para pico-bootLoader. Dibuja el propio haz, con su brillo, y suena como el AY-3-8912. Se han probado 21 cartuchos.

<img src="docs/vectrex.png" width="400"> 

## Placa

Una **Waveshare RP2350-PiZero** (HW_CONFIG 7) con 8 MB de PSRAM soldados, con [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader). Es la única placa en la que se ha probado. El código también compila para las placas HSTX de Frank, pero ahí no lo ha probado nadie todavía.

La imagen sale por HDMI, o por una pantalla ILI9341 si está conectada: [cableado y táctil](https://github.com/SolverTwins/pico-bootLoader-extra/blob/main/docs/SCREEN.es.md).

> **Overclock: lee esto antes.** El programa pone el RP2350 a 504 MHz y 1,70 V. Ese voltaje queda muy fuera de lo que especifica el fabricante y a la larga puede dañar la placa. No todos los chips arrancan a esa velocidad. Y no todas las pantallas dan imagen: unas van bien, en otras tiembla o se corta, y algunas teles no enseñan nada. Lo usas bajo tu responsabilidad; un disipador ayuda con el calor, no con el voltaje.

## Versión 0.11

- **About**, en los ajustes, y el día y la hora en que se hizo el programa.

**Todavía no se ha probado en una placa**, solo en el PC y, algunos programas, en un simulador de la placa. Las fuentes de la versión anterior están en el historial, y las de la 0.9.6 en la rama `v0.9.6`.

Desde la 0.10:

- **About**, en los ajustes: la máquina, con juegos moviéndose en la pantalla, y quién ha hecho cada parte. La idea y el estilo son de Frank Hoedemakers.

## Instalar

1. Prepara la tarjeta con [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader).
2. Lo más fácil es el paquete completo de [pico-bootLoader-extra](https://github.com/SolverTwins/pico-bootLoader-extra/releases): lleva este programa, su dibujo en el menú y un script de Windows que copia tus juegos a su carpeta.
3. A mano: copia el `.uf2` en `/emu/7` de la tarjeta y añade su línea a `/emu/console.txt`:

```
picoVectrex;vectrex;Vectrex
```

## Archivos en la tarjeta

| Archivo | Dónde |
|---|---|
| La ROM de la consola, 8 KB (el `exec_rom.bin` de `vectrex.zip`, de MAME) | `/BIOS/vectrex.rom` |
| Cartuchos: `.vec`, `.bin`, `.gam`, o un `.zip` con uno | `/roms/VECTREX` |

## Mandos

| Mando | Vectrex |
|---|---|
| Cruceta | Palanca |
| A, B, X, Y | Botones 4, 3, 2 y 1 |
| START | Botón 4 |
| SELECT + START | Ajustes, y salir del juego |
| START + A | Imágenes por segundo |

## Estado

Probado en la RP2350-PiZero por Jose el 31 de diciembre de 2026. En el PC, 21 cartuchos arrancan y se ven bien, y la imagen y el sonido de varios se compararon con MAME. En los ajustes se elige el color de los vectores y cuanto empuja la palanca.

## ¿Algo va mal?

[Abre una incidencia](https://github.com/SolverTwins/pico-vectrex/issues/new/choose) y di qué juego es, qué pasa y qué número sale con START + A. Cada programa tiene su propia lista, para ir arreglando los juegos uno a uno.

Como se compila, los créditos y la licencia: en el [README en inglés](README.md#building).
