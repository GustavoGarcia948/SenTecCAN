# Bitácora de práctica: GitHub y LED Blink

## Objetivo

Clonar el proyecto, crear una rama de trabajo, modificar el intervalo del LED Blink, documentar los cambios y, cuando se autorice, subirlos al repositorio correspondiente. La entrega también pide regresar a la rama principal.

## Proyecto

- Repositorio de referencia: [eagarciaj/SenTecCAN](https://github.com/eagarciaj/SenTecCAN)
- Fork personal: [GustavoGarcia948/SenTecCan](https://github.com/GustavoGarcia948/SenTecCan)
- Rama principal observada: `main`
- Rama de práctica creada localmente: `practica/led-blink-delay`
- Archivo del LED: `main.c`

## Pasos realizados

1. Se comprobó que la carpeta local de destino estaba vacía.
2. Se instaló Git for Windows usando `winget`, ya que Git no estaba disponible inicialmente en la terminal.
3. Se clonó el repositorio de referencia en la carpeta local de trabajo:

   ```powershell
   git clone https://github.com/eagarciaj/SenTecCAN.git "<ruta-local>"
   ```

4. Se revisó el estado del clon: estaba en `main`, sincronizado con `origin/main` y sin cambios locales.
5. Se creó la rama local para la práctica:

   ```powershell
   git switch -c practica/led-blink-delay
   ```

6. Se confirmó que la rama activa es `practica/led-blink-delay`.
7. El primer intento de publicación en el repositorio de referencia devolvió un error HTTP 403: la cuenta `GustavoGarcia948` no tenía permiso de escritura.
8. Se creó un fork personal. Se comprobó que el remoto `fork` ya estaba configurado y apuntaba al fork; `origin` se conservó apuntando al repositorio de referencia:

   ```powershell
   git remote -v
   ```

9. Se publicó la rama de práctica en el fork:

   ```powershell
   git push -u fork practica/led-blink-delay
   ```

10. Después de sincronizar los cambios de la práctica, se regresó a la rama principal local:

    ```powershell
    git switch main
    ```

## Estado inicial del LED

En `main.c`, la macro `LED_HALF_PERIOD_MS` tiene el valor `1000`. El programa alterna el LED después de cada medio período: permanece 1000 ms encendido y 1000 ms apagado, para un ciclo completo de 2000 ms (0.5 Hz).

## Cambio realizado

Como el docente no especificó un valor, se acordó usar **500 ms por estado**. En `main.c`, se cambió `LED_HALF_PERIOD_MS` de `1000` a `500` y se actualizó el comentario para reflejar el nuevo período: 500 ms encendido y 500 ms apagado, un ciclo completo de 1000 ms (1 Hz).

## Verificación

- Se revisó el cambio en `main.c` y `git diff --check` no reportó errores al respetar los finales de línea CRLF del archivo.
- No se ejecutó una compilación: este entorno no tiene instalados CMake, Ninja ni el Pico SDK.
- Los commits de la práctica incluyen `5332bd3` (cambio del LED y bitácora), `8fffd2f` (actualización del estado remoto), `b9903e9` (registro del fork y del primer push) y `4fa7b45` (actualización final de la bitácora).
- El push final al fork avanzó la rama desde `b9903e9` hasta `4fa7b45` y configuró el seguimiento de `fork/practica/led-blink-delay`.
- Se verificó que el remoto `fork` contiene la rama `practica/led-blink-delay` en `4fa7b45`.

## Pendiente

- Compilar desde el entorno configurado para Raspberry Pi Pico y, si está disponible, probar el parpadeo en la placa.
- La rama está publicada en el fork personal; no se pudo publicar en el repositorio de referencia porque GitHub devolvió 403 por permisos.

> La rama publicada está en el fork personal; el repositorio original del docente no fue modificado.
