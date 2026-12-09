# Bitácora de práctica: GitHub y LED Blink

## Objetivo

Clonar el proyecto, crear una rama de trabajo, modificar el intervalo del LED Blink, documentar los cambios y, cuando se autorice, subirlos al repositorio correspondiente. La entrega también pide regresar a la rama principal.

## Proyecto

- Repositorio de referencia: [eagarciaj/SenTecCAN](https://github.com/eagarciaj/SenTecCAN)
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

## Estado inicial del LED

En `main.c`, la macro `LED_HALF_PERIOD_MS` tiene el valor `1000`. El programa alterna el LED después de cada medio período: permanece 1000 ms encendido y 1000 ms apagado, para un ciclo completo de 2000 ms (0.5 Hz).

## Cambio realizado

Como el docente no especificó un valor, se acordó usar **500 ms por estado**. En `main.c`, se cambió `LED_HALF_PERIOD_MS` de `1000` a `500` y se actualizó el comentario para reflejar el nuevo período: 500 ms encendido y 500 ms apagado, un ciclo completo de 1000 ms (1 Hz).

## Verificación

- Se revisó el cambio en `main.c` y `git diff --check` no reportó errores al respetar los finales de línea CRLF del archivo.
- No se ejecutó una compilación: este entorno no tiene instalados CMake, Ninja ni el Pico SDK.

## Pendiente

- Compilar desde el entorno configurado para Raspberry Pi Pico y, si está disponible, probar el parpadeo en la placa.
- Revisar el resultado y completar esta bitácora con las evidencias.
- Subir la rama de práctica al repositorio; el docente confirmó el permiso de escritura.
- Regresar a `main` al completar la actividad.

> Aún no se han subido cambios a GitHub.
