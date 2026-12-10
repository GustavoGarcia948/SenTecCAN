# Bitácora de práctica: GitHub y LED Blink

## Propósito de la práctica

La actividad consistió en obtener el proyecto SenTecCAN, crear una rama independiente, cambiar el retardo del LED Blink, publicar el trabajo en GitHub, volver a la rama principal y dejar constancia del proceso. Esta bitácora relata las etapas en el orden en que ocurrieron, incluidos los problemas y sus soluciones.

## Proyecto y destino del trabajo

- Repositorio de referencia: [eagarciaj/SenTecCAN](https://github.com/eagarciaj/SenTecCAN)
- Fork personal: [GustavoGarcia948/SenTecCAN](https://github.com/GustavoGarcia948/SenTecCAN)
- Rama principal del proyecto: `main` (la consigna la llama “rama maestra”).
- Rama de trabajo: `practica/led-blink-delay`.
- Archivo modificado: [`main.c`](./main.c).
- Plataforma definida por el proyecto: Raspberry Pi Pico (RP2040), Pico SDK y FreeRTOS, según [`CMakeLists.txt`](./CMakeLists.txt).

En los ejemplos siguientes se escribe `git` por brevedad. Como la terminal de este equipo no encontró Git en el `PATH`, los comandos se ejecutaron usando la ruta completa `& 'C:\Program Files\Git\cmd\git.exe'` delante del subcomando.

## Relato del trabajo

### 1. Preparación del entorno

Primero revisamos la carpeta local destinada al proyecto y comprobamos que estaba vacía. Al intentar consultar Git desde la terminal, Windows indicó que `git` no se reconocía. Esto significaba que Git aún no estaba instalado; por eso instalamos Git for Windows con `winget`. La instalación terminó correctamente y reportó Git `2.56.1.windows.2`.

La primera ventana de VS Code se había abierto antes de instalar Git y todavía no lo detectaba. Recargamos la ventana y, para evitar que dependiera de la actualización del `PATH`, ejecutamos Git con su ruta completa. En PowerShell, el operador `&` al inicio permite ejecutar un programa cuyo nombre está entre comillas:

```powershell
& 'C:\Program Files\Git\cmd\git.exe' --version
```

La terminal respondió con la versión instalada. Así confirmamos que Git estaba listo antes de clonar el proyecto.

### 2. Clonación y revisión inicial

Clonamos el repositorio público del docente en la carpeta local de trabajo:

```powershell
git clone https://github.com/eagarciaj/SenTecCAN.git "<ruta-local>"
```

Clonar permitió tener una copia local para trabajar con Git, sin cambiar el contenido del repositorio remoto. Después comprobamos que la rama activa era `main`, que seguía a `origin/main` y que no había cambios locales pendientes. `origin` quedó asociado al repositorio del docente.

### 3. Creación de la rama de práctica

Antes de editar el firmware creamos una rama separada:

```powershell
git switch -c practica/led-blink-delay
```

Git confirmó el cambio a `practica/led-blink-delay`. Trabajar en esta rama aisló la práctica de `main`: los cambios podían prepararse y publicarse sin modificar la rama principal.

### 4. Análisis del funcionamiento original

En [`main.c`](./main.c) localizamos la tarea `blink_led_task`. La tarea alterna el estado del LED y espera entre transiciones usando `vTaskDelayUntil`; el tiempo definido en milisegundos se transforma a ticks mediante `pdMS_TO_TICKS`.

La macro `LED_HALF_PERIOD_MS` valía inicialmente `1000`. Es el tiempo entre cada cambio, no el ciclo completo: el LED permanecía un segundo encendido y un segundo apagado. Por tanto, un ciclo completo duraba `1000 + 1000 = 2000 ms`, equivalente a `0.5 Hz` (medio ciclo completo por segundo).

### 5. Modificación del retardo

La consigna no indicaba un valor concreto, así que acordamos usar `500 ms` por estado. Cambiamos `LED_HALF_PERIOD_MS` de `1000` a `500` y actualizamos el comentario del código para que describiera el nuevo ritmo:

```diff
-#define LED_HALF_PERIOD_MS 1000
+#define LED_HALF_PERIOD_MS 500
```

Con el cambio, el LED está encendido durante 500 ms y apagado durante 500 ms. El ciclo completo dura `500 + 500 = 1000 ms`, por lo que la frecuencia es `1 Hz`. El LED completa el doble de ciclos por segundo que antes. No cambiamos la tarea de FreeRTOS ni la lógica CAN del proyecto; el ajuste funcional se limitó al intervalo del parpadeo.

### 6. Primer intento de publicación y diagnóstico del 403

Una vez hecho el cambio, intentamos publicar la rama en el repositorio original. Git Credential Manager abrió el navegador para autorizar la cuenta de GitHub. El flujo regresó a una dirección local `127.0.0.1`; aunque esa página se vio en blanco, al volver a la terminal pudimos leer el resultado del `push`.

GitHub respondió `403 Permission denied`. La autenticación había identificado la cuenta, pero esta no tenía permiso de escritura en el repositorio del docente. Aprendimos que un repositorio público se puede ver y clonar, pero eso no concede permiso para subirle cambios. Repetir el `push` al mismo destino no resolvería esa falta de acceso.

### 7. Creación y comprobación del fork

Como alternativa, creamos un fork: una copia del proyecto bajo nuestra cuenta de GitHub. Al intentar agregar un remoto llamado `fork`, Git respondió `remote fork already exists`. En lugar de reemplazarlo, revisamos las direcciones configuradas:

```powershell
git remote -v
```

La salida confirmó que `origin` apuntaba al repositorio del docente y que `fork` apuntaba a nuestra copia. Reutilizamos ese remoto. Esta distinción fue importante: publicar en `fork` sube el trabajo a nuestra cuenta, pero no modifica automáticamente el repositorio original.

También aclaramos que GitHub Pages (una dirección que termina en `github.io`) sirve para mostrar sitios web; no es el lugar donde se envía una rama local. El `push` se debe ejecutar desde la terminal del proyecto.

### 8. Publicación de la rama en el fork

Con el remoto correcto verificado, publicamos la rama:

```powershell
git push -u fork practica/led-blink-delay
```

Git solicitó autenticar Git Credential Manager; completamos la autorización en el navegador y regresamos a la terminal. El comando terminó indicando que `practica/led-blink-delay` seguía a `fork/practica/led-blink-delay`. Luego verificamos que la rama existía en el remoto con:

```powershell
git ls-remote --heads fork practica/led-blink-delay
```

Así confirmamos la publicación en el fork. No creamos una Pull Request, por lo que el repositorio original del docente permaneció sin cambios.

### 9. Regreso a la rama principal

Después de publicar el trabajo, regresamos la copia local a `main`:

```powershell
git switch main
```

Git confirmó el cambio y mostró que `main` estaba actualizada con `origin/main`. La rama de práctica no se borró: permanece publicada en el fork.

## Dificultades y lo aprendido

Durante el proceso diferenciamos varios conceptos que al principio podían confundirse:

- **Instalación frente a detección de Git:** instalar Git no actualizó automáticamente la terminal ya abierta. Recargar VS Code y usar la ruta completa permitió comprobar y ejecutar Git.
- **Sintaxis de PowerShell:** al ejecutar el programa por una ruta con espacios, se necesita el operador `&` delante de la ruta entre comillas.
- **Autenticación frente a autorización:** iniciar sesión autentica la cuenta, pero el servidor también verifica si esa cuenta tiene permiso de escritura. El error 403 se debió a autorización insuficiente en el repositorio original.
- **Repositorio original frente a fork:** `origin` siguió siendo el remoto del docente; `fork` fue el destino donde sí pudimos publicar. El fork no integra automáticamente los cambios al original.
- **Sitio web frente a repositorio:** GitHub Pages muestra un sitio; Git y sus remotos gestionan ramas y commits.
- **Credenciales:** el flujo del navegador no requiere compartir contraseñas, tokens ni códigos de autorización. Ninguno se incluyó en esta bitácora.

## Verificación, resultado y limitaciones

Revisamos el diff y confirmamos que el cambio de código correspondía al retardo y su comentario. Para comprobar espacios en blanco respetando los finales de línea CRLF de `main.c`, usamos:

```powershell
git -c core.whitespace=cr-at-eol diff --check
```

La rama `practica/led-blink-delay` se publicó en el [fork personal](https://github.com/GustavoGarcia948/SenTecCAN/tree/practica/led-blink-delay), y la copia local terminó en `main`. El repositorio original no se modificó porque la cuenta no tenía permiso de escritura.

No compilamos el firmware ni probamos el parpadeo físicamente: en este entorno no estaban disponibles CMake, Ninja ni el Pico SDK, y no se hizo una prueba con la placa. Por lo tanto, el cambio está revisado en el código y publicado en el fork, pero la compilación y la comprobación en hardware quedan pendientes.

## Elaboración de la documentación

La bitácora se fue completando durante la práctica y luego se revisó para que distinguiera claramente el repositorio original del fork, explicara el error 403 y describiera cómo se solucionó. A solicitud del estudiante, esta versión de Markdown se exportó a un PDF guardado en la carpeta local del proyecto. La exportación no modificó el firmware.

## Conclusión

La práctica permitió recorrer el flujo completo de trabajo con Git: clonar, crear una rama, realizar un cambio acotado, comprobarlo, publicarlo en un remoto permitido y volver a la rama principal. El obstáculo principal fue distinguir entre que el repositorio fuera público y tener permiso para escribir en él; el fork resolvió esa limitación sin alterar el proyecto del docente.
