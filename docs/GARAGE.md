# Qué se modificó

Base: GT4 SpecII Revisited v1.1.1 (`8f150b19`), motor GT3 Revisited `0f3e7432`.
Todo está en la rama `garage` (secciones 1 a 15). Cada sección dice qué se tocó.

## 1. Tamaño de ruedas en GT Auto

Llanta 13 a 22, perfil y anchos delantero/trasero, por auto. Se guarda en la partida, en bytes del registro del auto que
el juego no usa (`+0x16E` a `+0x177` de cada hoja de ajustes).

- `sim/wheel_size.h` (nuevo): formato, lectura y escritura de la medida.
- `menu/wheel_size_shop.h/.cpp` (nuevos): opciones, nombres y textos (español/inglés).
- `menu/mod_wheel_lists.cpp`: botones nuevos en la tienda; también acomoda "ruedas de la marca" y "usadas".
- `menu/game_car.cpp`, `menu/faces_car.h`, `menu/game_records.cpp`: probar, comprar y consultar la medida.
- `sim/car_spec.cpp`: la medida en la física. `race/car_spec.h/.cpp`, `app/race_world.cpp`: el dibujo en carrera.
- `app/wheel_icon.h`: botones con el número dibujado.
- `net/car_choice.cpp`: el online no acepta autos con medida propia.

## 2. Altura real en el showroom

- `app/menu_cars.h/.cpp`, `race/car_visual.h`: los menús muestran la altura y las ruedas del auto del garaje, no las del modelo.

## 3. Taller "Motor y caja" en GT Auto

Motor, turbo, caja y transmisión de cualquier auto del disco.

- `menu/workshop.h/.cpp` (nuevos): lógica, precios, compra y botón en GT Auto.
- `menu/workshop_icon.h` (nuevo): ícono propio, un PNG embebido.
- `app/screen_workshop.cpp` (nuevo): la pantalla.
- `app/app.h`, `app/screen_menu_viewer.cpp`: apertura de la pantalla.
- `app/car_picker.h/.cpp`: el aviso "Only cars this lobby allows" ahora es configurable.
- `menu/game_car.cpp`: funciones para listar, instalar y cotizar piezas.

## 4. Enganches comunes

- `menu/runtime.h/.cpp`, `menu/game_natives.cpp`, `menu/game_internal.h`: conexiones entre los menús y lo anterior.
- `app/menu_page_drawer.h`: dibuja los botones de medida y el ícono del taller. **Ojo con los .dds:** acá se buscan las
  imágenes de los menús, así que es un posible punto de cruce con ese trabajo.

## 5. Pruebas

- `tests/test_wheel_size.cpp`, `tests/test_workshop.cpp` (nuevos).

Todas las rutas son relativas a `src/gt4r/`, salvo `tests/`.

## 6. Texturas .dds en packs de PCSX2 (agregado 2026-12-25)

- `patches/engine/zz-pcsx2-dds.patch` (nuevo, ya aplicado en `engine/gt3r`): los packs aceptan `.dds` además de `.png`.
  Lector en `src/formats/dds_reader.h/.cpp` (BC1, BC2, BC3, BC7 y RGBA de 32 bits), con `third_party/bcdec`.
- `src/gt4r/settings/pcsx2_pack.cpp`: la detección de imágenes 16:9 sigue mirando solo los PNG.
- `tests/test_dds.cpp` (nuevo).

## 7. Dos jugadores en dos monitores (agregado 2026-12-25)

- Settings > Display > Two-player split: "Two monitors" y "Two monitors, swapped" (`[video] split_screen = two_monitors | two_monitors_swapped`).
- `settings/monitor_span.h/.cpp` (nuevos): elige los dos monitores y ubica cada vista. `app/app.h`, `app/app.cpp`, `app/app_settings.cpp`: la ventana sobre los dos.
- `app/screen_split.cpp`: cada jugador con vista, espejo y HUD de carrera individual; pausa y resultados en ambos.
- `app/race_world.h/.cpp`: `WorldSetup::whole_views`, cada vista con la calidad de un jugador (distancia, listas, chispas, asfalto mojado, espejo).
- `app/race_hud.cpp`: las agujas del tablero, por jugador. `settings/video.*`, `app/screen_settings.cpp`: la opción.
- `tests/test_monitor_span.cpp` (nuevo).

## 8. Autos del garaje en 2 jugadores (agregado 2026-12-25)

Error "The car database has no car .": Arcade guarda el auto de garaje de cada jugador en `car_garage` / `car_garage_2p`, y
nadie se lo pasaba a la carrera (faltaba en el proyecto original).

- `menu/game.h`: `RaceRequest::garage_cars`. `menu/game_natives.cpp` (`complete_race_request`): lo llena para `split_battle`.
- `menu/runtime.cpp`: se lo deja a la pantalla de carrera.
- `app/screen_split.cpp`: cada auto de garaje corre con sus piezas, ajustes, medida de ruedas, pintura y desgaste. Usa sus
  propios neumáticos (salvo en tierra y nieve) y sus propios ajustes de ASM/TCS.

## 9. Preparación del motor (agregado 2026-12-25)

En "Motor y caja", por auto: potencia extra, límite de RPM, salto del corte, petardeo en el corte y explosión al pasar cambios.
Se guarda en los mismos bytes libres que la medida de ruedas; se siguen leyendo los autos guardados con la forma anterior.

- `sim/wheel_size.h`: `EngineTune` y `OwnSetup` (ruedas + motor juntos). `kBangStage`: etapa mínima de turbo para las explosiones (2).
- `sim/car_spec.h/.cpp`: el límite propio, sin que cambie el par que el motor ya tenía más abajo.
- `sim/rules_drive.h/.cpp`, `sim/rules_build.cpp`, `sim/session.cpp`: `limiter_drop`, el salto (500 en el juego original).
- `audio/car_sound.h/.cpp`, `audio/sim_sound_state.cpp`: `TuneBangs` decide cuándo explota; volumen y llama según la etapa.
- `race/exhaust_flames.h/.cpp`: `fire(tamaño)`.
- `menu/workshop.h/.cpp`, `app/screen_workshop.cpp`: opciones, precios y pantalla.
- `net/car_choice.cpp`: el online tampoco acepta autos con esta preparación.
- Pruebas: `test_wheel_size.cpp`, `test_workshop.cpp`, `test_clutch_pedal.cpp` (`engine_tune_limiter_and_bangs`).

## 10. Volumen de cada sonido en carrera (agregado 2026-12-25)

Motor, escape, turbo, transmisión, explosiones, cubiertas, viento y rodadura, golpes y autos rivales. En Settings > Audio y con
Cuadrado en la pausa (1 y 2 jugadores). Se guarda en `config.ini`, `[audio] car_*`; lo que está en 100% no se escribe.

- `audio/car_volumes.h` (nuevo): la lista, los topes y la regla del turbo (el juego lo apaga en la cámara de atrás; arriba de 100% se agrega).
- `audio/car_sound.h/.cpp`: cada sonido por su volumen. `audio/race_sound.cpp`: los toma en cada paso.
- `app/screen_car_volumes.cpp` (nuevo): las filas, la página de la pausa y su aviso.
- `app/app.h`, `app/app_settings.cpp`, `app/screen_settings.cpp`, `app/screen_race.cpp`, `app/screen_split.cpp`: enganches.
- `app/screen_menu_viewer.cpp`: anota el idioma del juego (`[menus] language_seen`) para los textos de estas filas.
- Prueba: `test_sound_race.cpp` (`car_volumes_each_kind`) mide cada sonido por separado.

## 11. GT Auto rediseñado (agregado 2026-12-25)

Íconos nuevos, una sola pantalla de ruedas y una de altura. Se dibujan sobre la página del juego `WheelMakerRoot` (fondo, encabezado,
fuentes, ayuda y auto son los suyos). Reemplaza los botones de medida de la sección 1 y el botón de la sección 3.

- `menu/auto_shop.h/.cpp` (nuevos): botones de "Motor y caja" y "Suspensión", y las dos pantallas.
- `menu/auto_art.h/.cpp`, `menu/auto_icons.h` (nuevos): íconos y signos. Se borró `menu/workshop_icon.h`.
- `menu/wheel_size_shop.h/.cpp`: reescritos (`WheelFit`): ancho, perfil y pulgadas por eje.
- `sim/wheel_size.h`: el perfil propio es por eje (marcas `0x5C` y `0x5D` si es uno solo). Lo guardado antes se lee igual.
- `menu/mod_wheel_lists.cpp`, `app/wheel_icon.h`: sin las barras ni los círculos con números.
- `menu/faces_car.h` (`CarStand`), `app/menu_cars.cpp`: auto de costado, y la carrocería se inclina si cambiaste las alturas.
- `menu/runtime.h/.cpp`, `app/screen_menu_viewer.cpp`: `own_keys`, `own_step`, `own_shown`; cuadrado y círculo tienen uso propio (triángulo sale, como en todo el juego).
- `app/menu_page_drawer.h`: signos propios y miniaturas de todas las marcas.
- La altura es la de Ajustes de suspensión (`+0x13C` / `+0x13E` de la hoja en uso). Rango libre de 5 a 350 mm en las dos pantallas
  (`menu/game_internal.h`: `kLowestRide`, `kHighestRide`; `menu/game_car.cpp`: `getSuspensionRange`). La suspensión de altura fija sigue fija.
- Pruebas: `test_wheel_size.cpp`, `test_workshop.cpp` (`disc_auto_shop_pages`), `test_menu_run.cpp`.
- Ruedas en autos bajados: `race/car_spec.h/.cpp` (`own_stance`, `note_ride_height`) y `race/car_pose.cpp` (`drawn_hub`). El juego limita cuánto
  sube la rueda en el guardabarros; en un eje más bajo o con ruedas más grandes que de serie ya no, porque la hundía en el piso.

## 12. Control de largada (agregado 2026-12-25)

Segundo limitador de RPM, por auto, en "Motor y caja". Se activa con el auto quieto: freno, embrague (si hay uno propio) y acelerador al final.

- `sim/launch.h` (nuevo): la secuencia (`Launch::step`): `Off`, `Braked`, `Ready`, `On`.
- `sim/wheel_size.h`: `EngineTune::launch_100`; forma nueva del guardado (marca `>= 0x80`, con suma de control). Las anteriores se leen igual.
- `sim/rules_drive.h/.cpp`, `sim/car_spec.h/.cpp`, `sim/session.cpp`: el corte; solo con la computadora (tipo 18) puesta.
- `audio/sim_sound_state.cpp`: explosiones y llamas con turbo etapa 2 o más.
- `app/race_hud.h/.cpp`, `app/race_world.h/.cpp`, `app/screen_race.cpp`, `app/screen_split.cpp`: el texto LAUNCH.
- `menu/workshop.h/.cpp`, `app/screen_workshop.cpp`: la fila y su bloqueo (`Workshop::Ecu`).
- Corrección en `Workshop::sold`: 55 autos del Spec II no tienen fila `df_pt_<auto>`; "Volver todo a original" los dejaba sin motor
  y no aparecían como donantes. Ahora se leen por la fila del auto.
- Pruebas: `test_wheel_size.cpp`, `test_clutch_pedal.cpp` (`launch_control_on_the_grid`), `test_workshop.cpp` (`disc_workshop_stock_every_car`).

## 13. Autos preparados en 2 jugadores y "Mis autos" (agregado 2026-12-26)

Al elegir un auto en Arcade > 2 jugadores se abre "Preparar auto" (gratis, sobre una copia). Se puede guardar en "Mis autos".

- `menu/battle_cars.h/.cpp` (nuevos): `CarBuild` (el auto que se arma) y `BattleCars` (los de cada jugador, los guardados, los botones
  de la página `ArcadeProject::SplitRoot` y sus flechas). Cada auto es un `MCarGarage` puesto en `car_garage` / `car_garage_2p`.
- `app/screen_battle_car.cpp` (nuevo): las páginas "Preparar auto" y "Mis autos".
- `menu/workshop.h/.cpp`, `app/screen_workshop.cpp`: "Motor y caja" sobre un auto suelto, sin costo; la ECU se pone con el control de largada.
- `app/car_preview3d.h/.cpp`: `draw_side`, el auto de costado con sus ruedas y altura.
- `menu/game.h` (`RaceRequest::GarageCar::built`), `menu/game_natives.cpp`, `app/screen_split.cpp`: corren con los neumáticos y ayudas elegidos.
- `menu/runtime.h/.cpp`, `app/screen_menu_viewer.cpp`, `app/app.h`: enganches.
- Archivo: `battle_cars.dat` en la carpeta de datos, con suma de control; uno dañado se aparta como `battle_cars.bad`.
- Prueba: `test_workshop.cpp` (`disc_battle_cars`, los 744 autos).

## 14. "Motor y caja" y las páginas de 2 jugadores con el aspecto de GT Auto (agregado 2026-12-26)

Páginas de la app dibujadas con las imágenes, letras, encabezado, línea de ayuda, flecha y autos del modo Gran Turismo (leídos del disco, no
incluidos). Reemplazan las pantallas de las secciones 3, 9, 12 y 13. Se sacó el límite de potencia.

- `app/game_page.h/.cpp` (nuevos): `GamePage`, la base de estas páginas; `GameAsk`, los diálogos; `GameCarList`, la lista de autos.
- `app/screen_car_list.cpp` (nuevo): de qué auto sale una pieza, y "Mis autos".
- `app/screen_workshop.cpp`, `app/screen_battle_car.cpp`: reescritos sobre esa base.
- `menu/auto_panel.h/.cpp`, `menu/auto_pages.h/.cpp` (nuevos): el dibujo y las páginas de ruedas y altura, sacados de `menu/auto_shop.cpp`; los usan
  GT Auto y los 2 jugadores.
- `menu/workshop.h/.cpp`: `curve_before`, `curve_after`. `menu/faces_car.h`: `CarStand::side`. `app/menu_cursor.h`: apuntar sin guion.

## 15. "Mis autos" en todo el modo Arcade (agregado 2026-12-26)

Botón nuevo en la selección de modo. Los autos guardados se modifican, duplican, renombran y borran, y corren en Carrera individual y Contrarreloj.

- `menu/arcade_cars.cpp` (nuevo): los enganches de `BattleCars` en los scripts de Arcade. El botón es el lugar libre de `GameRoot` (`LANBattle`, que
  el juego deja oculto). Auto nuevo: `MakerRoot`, `CarRoot` y `GarageRoot` del juego, con `making_`; al elegir abre GT Auto en vez de la carrera.
  Botón "Mis autos" en `MakerRoot`; después, el `SettingPopup` del juego con una fila más ("Rivales").
- `menu/battle_cars.h/.cpp`: pintura, alerón y reducción de peso en `CarBuild`; `rename`, `duplicate`, `laps`; lugares `kSolo` y `kOwn`.
- `sim/even_field.h/.cpp` (nuevo): `even_out` iguala potencia (factor de salida) y peso (porcentaje) de un rival; `drive_harder`, el nivel de manejo.
- `menu/game_natives.cpp`: `PickUpEnemyCars` busca rivales parecidos al auto armado; sin tracción delantera cuando pasa los 300 PS.
- `menu/game.h` (`RaceRequest::even`, `RaceResult::built`), `menu/runtime.cpp`, `app/screen_race.cpp`: la carrera con ese auto, hasta 1.200 PS en los rivales, y
  las cifras reales en la grilla.
- `menu/game_race.cpp`: un auto armado no entra en los récords del juego. Sus vueltas van a `battle_times.txt`, en la carpeta de datos.
- `app/screen_battle_car.cpp`: `BodyScreen` (pintura, alerón, peso). `app/name_entry.h` (nuevo): el teclado, sacado de ahí. `app/screen_car_list.cpp`,
  `app/game_page.h/.cpp` (`GameMenu`, `chip`): la lista con opciones. `menu/auto_art.cpp`: los íconos `mycars` y `weight`, dibujados por código.
- Pruebas: `test_workshop.cpp` (`disc_even_opponents_every_car`, `disc_kept_cars_body`).
