# Nioh1StatCaps

Mod nativo para **Nioh 1: Complete Edition (Steam `1.24.8.0`, Windows x64)** que muestra, al subir de nivel, en qué punto de rendimiento está cada estadística: rendimiento completo, soft cap o hard cap.

**Estado:** el diagnóstico de solo lectura funcionó en el juego el 2026-12-27 y la tabla coincide con diez efectos del menú. Los iconos se probaron en Nioh a 1920 × 1080: posición, colores y cambio de color al añadir puntos son correctos, y se oscurecen con la ayuda.

## Idea

- Un color **por efecto**, no por estadística: en Magia, el poder onmyo y la capacidad tienen curvas distintas.
- Aviso **antes** de gastar el punto: el color describe lo que rendirán los siguientes, no el último añadido.
- Caps calculados con la tabla del propio juego (`PlayerLevelupDatabase`), leída en memoria y sin modificar la partida.

## Etapas

1. **Diagnóstico:** DLL de solo lectura que guarda la tabla en un archivo al abrir el menú de nivel.
2. **Análisis:** comprobar los valores en el juego y definir los criterios de soft cap y hard cap.
3. **Interfaz:** mostrar los indicadores mediante `Nioh1UiFramework`.

## Criterio de color

Cada efecto se compara con su propio mejor tramo: la mayor ganancia media en cinco puntos seguidos, desde 5 hasta el límite de la estadística.

En reposo los iconos son blancos, como el texto del menú. Al subir una estadística, solo los suyos toman color según el nuevo valor, y vuelven a blanco si se quitan los puntos.

| Color | Rendimiento de los puntos que quedan |
|---|---|
| Verde | 75 % o más |
| Amarillo | Del 25 % al 75 % |
| Naranja | Menos del 25 %, pero todavía sube |
| Rojo | No vuelve a subir hasta el límite |

- Una subida que tarda varios puntos se reparte entre ellos. Un punto sin ganancia no se marca en rojo si el efecto sigue creciendo después.
- El color nunca mejora al subir la estadística.
- El límite importa: un efecto en rojo con límite 99 puede no estarlo con 200.
- Quedan fuera el ataque, que depende del arma, y Contra parálisis, cuyo origen se desconoce.

Los umbrales están en [CapCurve.h](src/caps/CapCurve.h) y los efectos en [EffectCatalog.h](src/caps/EffectCatalog.h). Para ver los cortes de una tabla capturada:

```text
build/release/CapReport.exe <ruta a levelup-table.csv>
```

## Iconos

A la derecha del «+1» aparece un icono por efecto, en este orden:

| Estadística | Iconos |
|---|---|
| Cuerpo | Vida (cruz) |
| Corazón | Ki (rayo) |
| Resistencia | Vida, peso máximo (pesa) |
| Fuerza | Peso máximo, Pulso de Ki (círculo con rayo) |
| Habilidad | Potencia de ninjutsu (un shuriken), Pulso de Ki |
| Destreza | Potencia de ninjutsu, capacidad de ninjutsu (dos shuriken) |
| Magia | Potencia onmyo (un talismán), capacidad onmyo (dos talismanes), reino yokai (escudo con calavera) |
| Espíritu | Potencia onmyo, vínculo con el espíritu guardián (magatama), reino yokai |

Al subir a la vez dos estadísticas que comparten un efecto, debajo de cada icono aparece cuánto aporta la suya con los puntos añadidos, del mismo color. Un 0 indica que esa estadística no suma nada. Si se sube una sola no se muestra, porque es el aumento del panel derecho. El peso va con un decimal, como en el menú. Los aportes siguen a `IconSize` solo entre el 75 % y el 100 %, para que se lean y no tapen la fila siguiente.

Los colores siguen los tonos del texto del juego (`RED`, `GREEN` y `ORANGE` de su lista, y el amarillo de la rareza «poco común»), más apagados para que un icono relleno no destaque más que los números.

Se dibujan por código al tamaño exacto de la pantalla, sin archivos de imagen. Se ocultan mientras hay un diálogo del juego abierto y se oscurecen al 44 % con la ventana de ayuda y con el cartel que confirma la subida, igual que el resto del menú. Con ese cartel también desaparecen los iconos que quedarían encima de él.

## Espacio para los iconos

Con `SpreadColumns`, el mod corre a la izquierda el valor nuevo (12 píxeles a 1920 × 1080) y el aumento (58) de las ocho estadísticas, y alinea con ellos los de la línea de nivel. El valor actual y la flecha se quedan en su sitio: la flecha es parte del fondo del panel. Los iconos pasan de 16 a 20 píxeles, con 32 de separación.

- El juego agrupa cada columna, así que el mod solo escribe cuatro posiciones horizontales (dos columnas y dos números del nivel) y, en cada una, la marca que pide aplicarla.
- Se mueven las cuatro o ninguna. Si alguna no está donde se espera o el juego no aplica el cambio, vuelven a su sitio y los iconos usan la disposición compacta.
- Con `SpreadColumns = Off` la tabla queda como la del juego.

**Estado:** probado en Nioh a 1920 × 1080 el 2026-12-27, también al cerrar y volver a abrir el menú. Falta probar en el juego `SpreadColumns = Off`.

## Números del panel derecho

Al subir puntos, el valor nuevo y el aumento de cada efecto toman el color de su icono, en un tono más vivo porque la letra es fina. Solo cambian los efectos que alimenta la estadística que se sube.

- Si el efecto llegó a su límite y no aumenta, se pone en rojo el valor actual.
- Si se suben dos estadísticas que comparten efecto, manda la seleccionada. Si no es una de ellas, se usa el peor color.
- Al quitar los puntos vuelven los colores del juego. Las filas sin icono no cambian.

**Junto con las cuatro posiciones anteriores, es lo único que el mod escribe en la memoria del juego:** los 16 bytes de color de esos textos. No toca estadísticas, partida ni tabla. Antes de escribir comprueba que cada texto sea el esperado; si falta alguno, no colorea ninguno y lo indica en el registro.

**Estado:** probado en Nioh a 1920 × 1080 el 2026-12-27.

## Configuración

`Nioh1StatCaps.ini`, junto a la DLL, permite elegir qué se muestra y con qué aspecto, con el juego abierto: se vuelve a leer cada vez que se abre el menú de subida de nivel.

**Qué se muestra** (`On` u `Off`, todo en `On` por defecto)

| Clave | Qué controla |
|---|---|
| `Enabled` | Todo el mod |
| `Icons` | Los iconos |
| `IconColors` | El color de los iconos. En `Off` quedan con `IdleColor` |
| `SharedValues` | Los aportes debajo de los iconos cuando se comparte un efecto. Necesita `Icons` |
| `SpreadColumns` | El movimiento de los valores nuevos y los aumentos para dar espacio a los iconos. Necesita `Icons` |
| `NumberColors` | El color de los números del panel derecho |
| `NumberCappedValue` | El rojo en el valor actual cuando el efecto ya no aumenta. Necesita `NumberColors` |
| `ShowLife`, `ShowKi`, `ShowEquipWeight`, `ShowKiPulse`, `ShowNinjutsuPower`, `ShowNinjutsuCapacity`, `ShowOnmyoPower`, `ShowOnmyoCapacity`, `ShowGuardianSpiritBond`, `ShowYokaiRealmResistance` | Cada efecto: su icono, su aporte y el color de su número. Los demás iconos de la fila ocupan el hueco |

**Aspecto**

| Clave | Valor por defecto | Uso |
|---|---|---|
| `ColorMode` | `Raised` | `Raised`: solo toman color los iconos de la estadística que se sube. `Always`: color siempre |
| `IconSize` | `100` | Tamaño en %, de 50 a 200. Con más de 125 (100 si `SpreadColumns` está en `Off`), las filas de tres iconos pueden salirse del menú o tapar el aumento |
| `IconOffsetX`, `IconOffsetY` | `0` | Desplazamiento a la derecha y hacia abajo, de -2000 a 2000, en píxeles de una pantalla de 1920 × 1080 |
| `IdleColor` | `#DEDCD6` | Icono sin subir la estadística |

| Rendimiento | Iconos | Números |
|---|---|---|
| 75 % o más | `FullColor` = `#60B26C` | `NumberFullColor` = `#4BF066` |
| Del 25 % al 75 % | `ReducedColor` = `#C8B060` | `NumberReducedColor` = `#FFE064` |
| Menos del 25 % | `MinimalColor` = `#CC8648` | `NumberMinimalColor` = `#FF9833` |
| No vuelve a subir | `CappedColor` = `#C8605E` | `NumberCappedColor` = `#FF6464` |

Los umbrales no se pueden cambiar: así cada color significa lo mismo para todos.

Sin el archivo, o si un valor no es válido, se usan los valores por defecto. El registro indica la primera línea ignorada.

## Instalar

Requiere NiohNativeModLoader y `Nioh1UiFramework` con la API 1. Sin el framework, el mod queda inactivo. No instala hooks. En la memoria del juego solo escribe el color de los números del panel derecho y la posición de los valores nuevos y los aumentos.

- **Instalar:** con Nioh cerrado, copiar `Nioh1StatCaps.dll` y `Nioh1StatCaps.ini` a `mods/Nioh1StatCaps/` dentro de la carpeta del juego.
- **Comprobar:** `Nioh1StatCaps.log`, en esa carpeta, muestra `ACTIVE`, `DRAWING` o `INACTIVE` con el motivo. Las líneas `numbers:` se refieren a los números del panel y las `columns:`, a las columnas.
- **Retirar:** con Nioh cerrado, borrar la carpeta `mods/Nioh1StatCaps`.

**Sin verificar en el juego:** la colocación en resoluciones distintas de 1920 × 1080, pantallas que no sean 16:9, otros idiomas, el límite de 200 y el aspecto durante las animaciones del menú.

## Compilar y probar

Desde una consola de desarrollo de Visual Studio x64 (`VsDevCmd.bat -arch=amd64`):

```text
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Las DLL quedan en `build/release/`: `Nioh1StatCaps.dll` es el mod, `Nioh1StatCaps.ini` su configuración y `Nioh1StatCapsDiagnostic.dll`, la herramienta de captura. La cabecera del framework se toma de `../Nioh1UiFramework/include`; se puede cambiar con `NIOH_UI_FRAMEWORK_INCLUDE_DIR`.

## Diagnóstico

No instala hooks, no llama a funciones del juego y no escribe en su memoria. Si `nioh.exe` no es exactamente la compilación prevista, queda inactivo.

**Instalar:** con Nioh cerrado, copiar solo la DLL a `mods/Nioh1StatCapsDiagnostic/` dentro de la carpeta del juego. Requiere NiohNativeModLoader.

**Probar:**

1. Abrir el menú de subida de nivel en un santuario y esperar un par de segundos en la página de las ocho estadísticas.
2. Añadir un punto a cada estadística, de arriba abajo, con una pausa de un segundo entre uno y otro. No hace falta confirmar.
3. Hacer una captura de pantalla a resolución completa.
4. Quitar los puntos, salir del menú, abrirlo otra vez y cerrar el juego.

**Resultado**, en la misma carpeta de la DLL:

| Archivo | Contenido |
|---|---|
| `diagnostic.log` | Estado: `ACTIVE`, `INACTIVE` con el motivo, `SAVED` o `ERROR` |
| `levelup-table.csv` | Tabla completa: una fila por valor y una columna por offset |
| `levelup-panes.csv` | Posición, tamaño y visibilidad de cada texto e imagen del menú, y sus cambios unas 30 veces por segundo |
| `levelup-stats.csv` | Estadísticas confirmadas y pendientes, límite y parámetros del personaje, hasta 500 filas |

Los CSV se reemplazan en la siguiente captura. Contienen datos del juego: no añadirlos a Git ni a paquetes.

**Retirar:** con Nioh cerrado, borrar la carpeta `Nioh1StatCapsDiagnostic`.

**Limitación:** el juego escribe por un instante los puntos pendientes sobre los confirmados para calcular su vista previa. El diagnóstico exige valores iguales en dos sondeos separados por 200 ms, pero una fila con ambos grupos idénticos debe revisarse.

## Evidencia

Análisis estático y resultado de la prueba en [menu-subida-nivel.md](../../research/menu-subida-nivel.md), disponible solo en el workspace local. Faltan por probar el límite de 200, valores altos y otros personajes.

## Licencia

El código fuente, las pruebas, los archivos de compilación y la documentación del proyecto están disponibles bajo la [licencia MIT](LICENSE), copyright (c) 2026 Taiel Alen Nunes.

Al distribuir el mod, incluir `LICENSE` junto a la DLL.
