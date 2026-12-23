# Hera y la Isla de los Huesos

Plataformas 3D para **Unreal Engine 5** en **Linux**. Hera, una foxterrier de pelo duro que camina sobre dos patas, recorre una isla volcánica para recuperar 8 huesos dorados y rescatar a 5 cachorros.

![Hera en la aldea con las nuevas texturas](Docs/texturas.png)

*Vista previa en Blender con las mallas del juego y las texturas nuevas. La iluminación y los materiales son aproximados.*

| Esprint a cuatro patas | Mordisco |
|---|---|
| ![Esprint](Docs/esprint.png) | ![Mordisco](Docs/mordisco.png) |

<details>
<summary>Hera de cerca y sus animaciones</summary>

![Hera de cerca](Docs/hera_detalle.png)

![Andar, correr, galopar, saltos, ataques y gestos](Docs/animaciones.png)

</details>

<details>
<summary>Renders anteriores de la isla</summary>

![Aldea](Docs/aldea.png)

| | |
|---|---|
| ![Hera](Docs/hera.png) | ![Rey Cangrejo](Docs/jefe.png) |
| ![Islas del cielo](Docs/cielo.png) | ![Naufragio](Docs/naufragio.png) |

</details>

> **Estado:** el núcleo del juego está probado, pero la capa de Unreal todavía no se ha compilado ni ejecutado con el motor real.

## Jugar

1. Descarga Unreal Engine 5 para Linux en <https://www.unrealengine.com/linux> (requiere cuenta de Epic) y descomprímelo.
2. Desde esta carpeta:

```bash
UE_ROOT=/ruta/a/UnrealEngine Scripts/jugar.sh
```

La primera vez compila el código, genera los materiales y compila sombreadores, así que tarda bastante. Para crear un ejecutable que no necesite Unreal: `UE_ROOT=... Scripts/empaquetar.sh` (queda en `Dist/`).

Hace falta una GPU con Vulkan y SM6. Si va lento, prueba `Scripts/jugar.sh -windowed -ResX=1280 -ResY=720` o baja la calidad desde la consola (`º` o `~`): `sg.GlobalIlluminationQuality 1`, `sg.ShadowQuality 1`.

## Texturas

Los seis PNG de `Texturas/` ya están incluidos. Al jugar o empaquetar, el editor los importa en `Content/Materials/` y genera los nueve materiales (el de la estela del esprint, `M_Estela`, reutiliza T_Luz). Los cambios en los PNG o en `Scripts/generar_materiales.py` se aplican al volver a ejecutar `Scripts/jugar.sh` o `Scripts/empaquetar.sh`.

Cada canal es una máscara lineal. Los colores proceden de las mallas y el material ajusta el detalle de cada superficie.

| Mapa | Rojo | Verde | Azul |
|---|---|---|---|
| T_Suelo | Arena y caminos | Hierba | Roca volcánica |
| T_Objetos | Madera | Piedra | Corteza |
| T_Fibras | Pelaje | Tela | Nervios de las hojas |
| T_Detalles | Caparazón | Galleta | Metal cepillado |
| T_Luz | Lava | Ondas de luz | Chispas |
| T_Agua | Pendiente X | Pendiente Y | Espuma |

Las coordenadas se calculan al crear cada malla. La proyección triplanar combina las vistas desde los tres ejes para cubrir también las paredes y sigue a Hera durante las animaciones. Las hojas usan coordenadas de la base a la punta.

Para recrear los PNG originales, ejecuta `python3 Scripts/generar_texturas.py` con NumPy, SciPy y Pillow. Este paso es opcional y sobrescribe los seis PNG.

## Controles

| Acción | Teclado y ratón | Mando |
|---|---|---|
| Moverse / cámara | WASD / ratón | Sticks |
| Saltar | Espacio | A |
| Planear con las orejas | Espacio en el aire, mantenido | A en el aire |
| Esprintar a cuatro patas | Mayús, mantenido | RT |
| Agacharse / pisotón en el aire | Ctrl o C | LT |
| Cola tornado | Clic izquierdo o E | X |
| Morder | Clic derecho o F | B |
| **Con alas:** aletazo | Espacio en el aire, cada pulsación | A en el aire |
| **Con alas:** picado / remontar | Ctrl o C, mantener / soltar | LT |
| **Con alas:** vuelo rápido | Mayús, mantenido | RT |
| Centrar cámara | R | LB |
| Pausa (Q o Y para salir) | P, Esc o Intro | Start |

**Combinaciones:** triple salto (tres saltos seguidos corriendo), voltereta atrás (agachada y quieta + salto), salto largo (agachada corriendo + salto), salto de pared y supersalto (salta justo después de un pisotón). Al saltar esprintando se conserva el impulso.

Cada pata suena al tocar el suelo, con un sonido distinto en arena, hierba, tierra, roca, grava volcánica, madera, piedra, metal, plataformas de luz y agua.

## Las alas de Ícaro

Al reunir 3 huesos aparecen en la plaza de la aldea. Con ellas, cada pulsación de salto en el aire da un aletazo que eleva a Hera; sustituyen al planeo con las orejas.

- **Planeo:** el stick marca el rumbo respecto a la cámara y Hera se inclina en las curvas. Sin tocarlo, frena y desciende despacio para aterrizar con precisión.
- **Picado:** gana velocidad al caer y, al soltar, la convierte en altura. Aterrizar en picado golpea como un pisotón.
- **Corrientes de aire:** las columnas en espiral suben a Hera sin aletear.
- **Aros:** cada uno da un acelerón. Pasar por el primero inicia una vuelta cronometrada a la isla; el récord se guarda.
- **Brújula:** al volar señala el hueso y el cachorro más cercanos, el siguiente aro y la aldea.
- **El sol:** por encima de 50 m la cera se derrite. Si se agota, las alas se cierran hasta que se enfríen.

| ![Circuito de aros](Docs/vuelo.png) | ![Sobre la costa](Docs/vuelo_mar.png) |
|---|---|

![Aletazo, planeo, viraje, picado y alas plegadas](Docs/alas.png)

El tacto del vuelo se ajusta en las constantes `kFlapUp`, `kCruise` y siguientes de `Core/Game.cpp`; los aros y las corrientes, en `World::placeSky()`.

## Qué toma de cada juego

- **Super Mario 64:** repertorio de saltos, objetivos en cualquier orden y un volcán que se sube en espiral.
- **Banjo-Kazooie:** galletas por toda la isla (50 dan un hueso), cachorros perdidos, una tortuga con pistas y un reto con botón y cuenta atrás.
- **Astro Bot:** planeo que derriba lo que hay debajo, golpe giratorio, rescates y un jefe con patrones claros.

El Rey Cangrejo despierta con 4 huesos. La partida se guarda sola en `Saved/hera_partida.txt`; bórralo para empezar de cero.

## Código

- `Source/Hera/Core/`: el juego entero en C++ sin dependencias (isla, físicas, enemigos, cámara, modelo y animación de Hera, sonido). Todo se genera por código: no hay modelos, texturas ni audios de terceros.
- `Core/Dog.cpp` esculpe a Hera y `Core/DogAnim.cpp` la anima: cada pose se calcula con cinemática inversa para que las patas pisen el suelo, y las orejas, la cola y el pañuelo cuelgan de muelles. El destello del esprint está en `Game::updateTrail`.
- `Source/Hera/Unreal/`: la capa que lee los mandos, dibuja, suena y muestra el marcador.
- `Scripts/generar_materiales.py`: crea los materiales en `Content/Materials`.
- `Tests/probar.sh`: compila el núcleo **sin Unreal** y lanza bots que consiguen los huesos con los mismos mandos que una persona.

Para retocar el tacto del salto, mira las constantes al principio de `Core/Game.cpp`; para mover cosas por la isla, `World::place()` en `Core/World.cpp`. Como la isla se crea al arrancar, no aparece en el editor hasta pulsar *Play*.
