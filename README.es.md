# pico-vectrex

[In English](README.md)

La GCE Vectrex en un RP2350, para pico-bootLoader. Dibuja el propio haz, con su brillo, y suena como el AY-3-8912. Se han probado 21 cartuchos.

<img src="docs/vectrex.png" width="400"> 

## Placa

Una **Waveshare RP2350-PiZero** (HW_CONFIG 7) con 8 MB de PSRAM soldados, con [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader). Es la unica placa en la que se ha probado. El codigo tambien compila para las placas HSTX de Frank, pero ahi no lo ha probado nadie todavia.

La imagen sale por HDMI, o por una pantalla ILI9341 si esta conectada: [cableado y tactil](https://github.com/SolverTwins/pico-bootLoader-extra/blob/main/docs/SCREEN.es.md).

**Overclock:** 504 MHz a 1,70 V, muy por encima de los limites oficiales del RP2350. No todos los chips lo aguantan. Lo usas bajo tu responsabilidad.

## Instalar

1. Prepara la tarjeta con [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader).
2. Lo mas facil es el paquete completo de [pico-bootLoader-extra](https://github.com/SolverTwins/pico-bootLoader-extra/releases): lleva este programa, su dibujo en el menu y un script de Windows que copia tus juegos a su carpeta.
3. A mano: copia el `.uf2` en `/emu/7` de la tarjeta y anade su linea a `/emu/console.txt`:

```
picoVectrex;vectrex;Vectrex
```

## Archivos en la tarjeta

| Archivo | Donde |
|---|---|
| La ROM de la consola, 8 KB (el `exec_rom.bin` de `vectrex.zip`, de MAME) | `/BIOS/vectrex.rom` |
| Cartuchos: `.vec`, `.bin`, `.gam`, o un `.zip` con uno | `/roms/VECTREX` |

## Mandos

| Mando | Vectrex |
|---|---|
| Cruceta | Palanca |
| A, B, X, Y | Botones 4, 3, 2 y 1 |
| START | Boton 4 |
| SELECT + START | Ajustes, y salir del juego |
| START + A | Imagenes por segundo |

## Estado

Probado en la RP2350-PiZero por Jose el 31 de diciembre de 2026. En el PC, 21 cartuchos arrancan y se ven bien, y la imagen y el sonido de varios se compararon con MAME. En los ajustes se elige el color de los vectores y cuanto empuja la palanca.

## Algo va mal?

[Abre una incidencia](https://github.com/SolverTwins/pico-vectrex/issues/new/choose) y di que juego es, que pasa y que numero sale con START + A. Cada programa tiene su propia lista, para ir arreglando los juegos uno a uno.

Como se compila, los creditos y la licencia: en el [README en ingles](README.md#building).
