[English](README.md) | **Español**

# GT4 SpecII Revisited - Garage

> [!IMPORTANT]
> **Es un fork no oficial, basado en GT4 SpecII Revisited v1.1.1.** No lo hacen ni le dan soporte los autores originales:
> si encontrás un problema, avisá en este repositorio y no en el de ellos.
>
> **Todo el crédito del port es de sus creadores:**
> - [sxdot y los colaboradores de GT4 SpecII Revisited](https://github.com/sxdot/GT4-SpecII-Revisited), el proyecto del que sale este fork
> - [Matthew Pulsipher y colaboradores](https://github.com/matt-pulsipher/GT4-revisited): GT4 Revisited y su motor, [GT3 Revisited](https://github.com/matt-pulsipher/GT3-revisited)
> - [TheAdmiester y el equipo de Spec II](https://www.theadmiester.co.uk/specii/): el mod Gran Turismo 4 Spec II
>
> Si querés apoyar el proyecto con una donación, los links del [README en inglés](README.md) son de ellos.

## Qué agrega

- **Ruedas en GT Auto:** llanta, perfil y ancho, adelante y atrás, además de las ruedas del juego.
- **Motor y caja:** cambio de motor, etapas de turbo, cajas y tracción, con la potencia que suma cada pieza.
- **Preparación:** límite de RPM, tipo de corte, potencia extra, petardeo y llamas.
- **Control de largada**, que se desbloquea con la ECU.
- **Altura libre** en cada eje; se ve en la carrera y en el showroom.
- **Mis autos en Arcade:** armás un auto desde el showroom del juego, lo guardás y lo corrés en Carrera individual, Contrarreloj o 2 Jugadores. Los rivales pueden igualarse a su potencia y peso.
- **2 jugadores:** con autos del garaje o armados en el momento, y cada uno en su monitor si querés.
- **Un volumen para cada sonido** de la carrera.
- **Imágenes DDS** en los packs de texturas de PCSX2.

<table>
  <tr>
    <td width="50%"><img src="docs/images/garage/mis-autos.webp" alt="Mis autos, un botón nuevo en Arcade"><br>Mis autos, un botón nuevo en Arcade</td>
    <td width="50%"><img src="docs/images/garage/gt-auto.webp" alt="GT Auto para un auto armado por vos"><br>GT Auto para un auto armado por vos</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/garage/motor.webp" alt="Cambio de motor, potencia extra y límite de RPM, con las curvas"><br>Cambio de motor, potencia extra y límite de RPM, con las curvas</td>
    <td width="50%"><img src="docs/images/garage/preparacion.webp" alt="Corte, petardeo y control de largada"><br>Corte, petardeo y control de largada</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/garage/ruedas.webp" alt="Ruedas: ancho, perfil y llanta, adelante y atrás"><br>Ruedas: ancho, perfil y llanta, adelante y atrás</td>
    <td width="50%"><img src="docs/images/garage/suspension.webp" alt="Altura de cada eje"><br>Altura de cada eje</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/garage/rivales.webp" alt="Rivales parejos, en las opciones de carrera"><br>Rivales parejos, en las opciones de carrera</td>
    <td width="50%"><img src="docs/images/garage/grilla.webp" alt="La grilla con rivales parejos: potencia y peso como los tuyos"><br>La grilla con rivales parejos: potencia y peso como los tuyos</td>
  </tr>
</table>

## Cómo instalarlo (Windows)

1. Instalá la versión oficial, [GT4 SpecII Revisited v1.1.1](https://github.com/sxdot/GT4-SpecII-Revisited/releases). Necesitás tu propia imagen del disco de Spec II.
2. Bajá el zip de la [última versión de Garage](https://github.com/Facus006/GT4-SpecII-Revisited-Garage/releases/latest).
3. Copiá `gt4r_gtauto.exe` en esa carpeta, al lado de `gt4r.exe`, y abrilo.

Hacé antes una copia de tu partida, porque usa la misma. La guía con todos los controles es `LEEME.txt`, dentro del zip.

## Límites conocidos

- Solo se probó sin conexión. El online no acepta autos con ruedas o preparación propias.
- Los rivales parejos se probaron en Tsukuba, y llegan hasta unos 1.200 HP.

## Más información

- [Qué se modificó en el código](docs/GARAGE.md) y [cómo se compiló](docs/GARAGE_BUILD.md).
- Todo lo que trae el proyecto original está en el [README en inglés](README.md).

Los cambios los ideó y probó [Facus006](https://github.com/Facus006); el código se escribió con Claude (IA). Licencia [MIT](LICENSE), como el original.

No incluye datos del juego. Gran Turismo es una marca de Sony Interactive Entertainment; este proyecto no tiene relación con Sony ni con Polyphony Digital.
