# Cambios de OpenWeatherPlace

## [1.2.1] - 2026-12-14

### Compatibilidad de la terminal

- Las compilaciones de Windows con MinGW incorporan el mismo manifiesto UTF-8 que los paquetes oficiales compilados con MSVC. Se corrige la lectura de nombres internacionales en la línea de comandos.
- Cada plataforma prueba el ejecutable real con Mérida, 東京, São Paulo y Zürich sin usar la red ni credenciales.

## [1.2.0] - 2026-12-14

### Pronóstico, actividades y calidad del aire

- `weather forecast` muestra hasta cinco días con intervalos de tres horas, rango de temperaturas y lluvia acumulada por fecha local.
- `weather plan` propone una hora para caminar, correr o ir en bicicleta según tus límites de viento, temperatura y probabilidad de precipitación. Si ninguna opción encaja, lo indica.
- `weather air` muestra la escala de OpenWeather de 1 a 5, PM2.5, PM10 y la hora de la medición en UTC.
- Los tres comandos aceptan nombres de ciudades, favoritos y salida JSON. Se aplican los mismos controles de red y validación que en las consultas actuales.

## [1.1.0] - 2026-12-14

### Favoritos y uso sin conexión

- Guarda, lista, renombra y elimina ubicaciones. Usa un alias como `@casa` para consultar las coordenadas elegidas sin repetir la búsqueda.
- Recupera observaciones con `--offline` sin usar la red. La salida indica la hora de la observación y la antigüedad de la copia. Borra el historial con `weather cache clear`.
- Compara dos o tres localidades con `weather compare`. Las comparaciones reutilizan datos guardados durante diez minutos. Usa `--refresh` para actualizarlos.
- Se conservan hasta 64 consultas por perfil local. No se almacena la clave de OpenWeather.

## [1.0.0] - 2026-12-14

### Clima actual y automatización

- Busca por nombre, estado y país. Elige entre localidades homónimas y consulta el clima por coordenadas.
- Guarda el idioma y las unidades. Consulta temperatura, sensación térmica, humedad, viento, amanecer, atardecer y hora local de la observación.
- Usa `--json` con códigos de salida estables para automatización.

### Seguridad y distribución

- Se requiere `API_KEY` en el entorno del proceso. Se retiró la lectura implícita de `.env`. Si utilizaste una clave en la versión anterior por HTTP, revócala y genera una nueva.
- HTTPS obligatorio, verificación TLS, redirecciones desactivadas, límites de descarga y tiempo, validación de entradas y errores sin datos sensibles.
- Dependencias fijadas mediante vcpkg. Compilación, pruebas, paquetes nativos y sumas SHA-256 para Windows x64, Linux x64 y macOS ARM64.
- Descarga el archivo de tu plataforma, descomprímelo y ejecuta `bin/weather --help` o `bin\weather.exe --help`.
