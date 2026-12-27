# Nioh1StatCaps · Instrucciones para agentes

Resolver las referencias locales desde el directorio de este archivo, incluso al iniciar en un subdirectorio. Leer [README.md](README.md).

Antes de consultar archivos superiores, comprobar que la raíz real de este repositorio corresponde a `mods/Nioh1StatCaps/` dentro del workspace Nioh identificado (`Z:\@ ARCANOTECNIA\Modding\Nioh`). El nombre de las carpetas por sí solo no basta.

- Solo si coincide, leer `../../AGENTS.md` una vez si aún no se ha leído. Aplicar sus reglas y resolver las guías comunes desde la raíz del workspace.
- Si está aislado o la identidad es incierta, no buscar instrucciones en directorios superiores. Si falta el archivo común o una guía necesaria, comunicarlo, no inferir su contenido y continuar solo con trabajo independiente de esas instrucciones.

## Herramientas locales del mod

- **Engram:** confirmar siempre el proyecto **`nioh1statcaps`** llamando a `mem_current_project` con la ruta absoluta de este directorio y pasar `project: "nioh1statcaps"` en todas las operaciones de memoria específicas del mod.
- **CodeGraph:** pasar `projectPath` apuntando a `mods/Nioh1StatCaps` al consultar el índice de código.
- **Exclusiones:** `.engram/` y `.codegraph/` se mantienen excluidos en `.git/info/exclude`.

## Reglas del mod

- **Solo lectura:** no escribir en la memoria de estadísticas, de la partida ni de la tabla del juego.
- **Datos del juego:** no incluir en Git ni en paquetes la tabla volcada ni otros datos extraídos del juego.
- **Evidencia:** `../../research/menu-subida-nivel.md` separa lo confirmado de lo deducido. Mantener esa distinción en el código y la documentación.
- **Autorizaciones:** no hacer `git commit`, `git push` ni despliegues en la carpeta de Steam sin autorización explícita del usuario. Verificar que `nioh.exe` esté cerrado antes de desplegar. No iniciar el juego ni modificar el ejecutable original.
