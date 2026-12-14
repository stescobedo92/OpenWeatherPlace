# OpenWeatherPlace

Consulta el clima desde la terminal con datos de [OpenWeather](https://openweathermap.org/api/current). Elige una localidad por sus coordenadas y obtén temperatura, sensación térmica, humedad, viento, amanecer, atardecer y hora local de la observación.

## Instalación

Descarga el paquete para Windows x64, Linux x64 o macOS Apple Silicon desde [Releases](https://github.com/stescobedo92/OpenWeatherPlace/releases). Compara su SHA-256 con la entrada correspondiente de `SHA256SUMS`, descomprímelo y ejecuta `bin/weather --help` o `bin\weather.exe --help`. Los ejemplos suponen que `bin` está en tu PATH.

Configura la variable de entorno `API_KEY` con una [clave de OpenWeather](https://home.openweathermap.org/api_keys). Puedes introducirla sin dejarla en el historial de comandos.

**PowerShell 7**

```powershell
$env:API_KEY = Read-Host -MaskInput "OpenWeather API key"
```

**Bash**

```bash
read -rsp 'OpenWeather API key: ' API_KEY
export API_KEY
```

Si usaste la versión antigua que enviaba la clave por HTTP, revoca esa clave. Desde la versión 1.0.0 la aplicación usa HTTPS y ha dejado de abrir archivos `.env` automáticamente.

## Uso

```sh
weather
weather places "Santiago"
weather "Santiago" --pick 2
weather "Mérida,MX" --lang es --units metric
weather --save-settings --lang en --units imperial
weather current "London,GB" --pick 1 --json
```

Sin argumentos, el programa pide una ciudad y, si hace falta, permite elegir entre cinco resultados. Usa comillas para nombres con espacios. En automatizaciones, consulta `places` y usa `--pick` con el índice desde 1. Si la búsqueda es ambigua, `--json` termina sin leer la entrada estándar.

- `--lang es|en` controla las descripciones y los mensajes. El idioma inicial es español.
- `--units metric|imperial` selecciona °C y m/s o °F y mph. El valor inicial es métrico.
- `--save-settings` guarda las opciones. Los cambios de una consulta se aplican solo a esa ejecución.
- El directorio de datos es `%LOCALAPPDATA%\OpenWeatherPlace` en Windows o `~/.openweatherplace` en Linux y macOS. Para cambiarlo, configura `OWP_HOME` con una ruta absoluta privada. En Unix se requiere que solo el propietario pueda acceder al directorio.
- `--json` emite un objeto por ejecución en stdout con idioma, unidades y el resultado de la operación. En caso de error, stderr recibe un objeto con `error` y `code`. Las fechas locales usan el desplazamiento UTC informado por el proveedor. Las marcas de tiempo Unix se expresan en segundos.

| Código | Significado |
| --- | --- |
| 0 | Operación completada |
| 2 | Entrada o argumentos inválidos |
| 3 | Clave ausente, inválida o sin acceso |
| 4 | Error de transporte, TLS o tiempo agotado |
| 5 | Cuota agotada |
| 6 | Sin resultados |
| 7 | Error de respuesta o formato |
| 8 | Problema con los datos locales |
| 9 | Se requiere seleccionar una localidad |
| 10 | Fallo interno |

## Favoritos, consultas sin red y comparación

```sh
weather favorites add casa "Mérida,MX" --pick 1
weather favorites list
weather "@casa"
weather "@casa" --offline
weather favorites rename casa hogar
weather compare "@hogar" "Madrid,ES" "Tokyo,JP" --pick 1
weather compare "@hogar" "Madrid,ES" --pick 1 --refresh --json
weather favorites remove hogar
weather cache clear
```

Los favoritos guardan las coordenadas elegidas. Hay un máximo de 64 favoritos. Los alias tienen de 1 a 40 bytes y se escriben sin espacios, barras ni el prefijo `@` al crearlos.

Las consultas actuales guardan las últimas 64 combinaciones de búsqueda, selección, idioma y unidades en el perfil local. `--offline` usa la misma combinación sin acceder a la red ni requerir una clave. El campo `age_seconds` mide los segundos desde que se guardó la copia. La hora de medición se encuentra en `observed_at`. Si no hay datos guardados la salida es 6.

Las comparaciones admiten dos o tres lugares. Se reutilizan copias de menos de diez minutos salvo que se use `--refresh`. `--pick` se aplica a cada búsqueda por nombre. Para selecciones distintas, guarda favoritos previamente. `cache clear` elimina el historial y conserva las preferencias y los favoritos.

## Pronóstico, actividades y calidad del aire

```sh
weather forecast "Monterrey,MX" --pick 1
weather plan "Monterrey,MX" --pick 1 --activity run --min-temp 12 --max-temp 25 --rain 20 --wind 5
weather plan "@casa" --activity bike --json
weather air "Mérida,MX" --pick 1 --json
```

[El pronóstico](https://openweathermap.org/api/forecast5) contiene hasta 40 intervalos de tres horas. El resumen agrupa por la fecha local de cada intervalo y muestra el rango de las temperaturas pronosticadas y la lluvia acumulada en milímetros. Los días extremos pueden estar incompletos. Se usa el desplazamiento UTC que devuelve el proveedor para toda la consulta.

`plan` descarta horarios pasados y valores fuera de los límites. Entre los candidatos prefiere menor probabilidad de precipitación, menos viento, temperatura más cercana al centro del rango y después la hora más próxima. No excluye horarios nocturnos. Si ningún horario cumple, devuelve `recommendation: null` en el JSON.

| Actividad | Temperatura | Viento máximo | Probabilidad máxima de precipitación |
| --- | --- | --- | --- |
| `walk` · caminar, opción inicial | 5 a 29 °C | 8 m/s | 30 % |
| `run` · correr | 5 a 24 °C | 6 m/s | 20 % |
| `bike` · bicicleta | 8 a 28 °C | 5 m/s | 20 % |

Los valores iniciales son preferencias ajustables. Usa enteros para `--min-temp`, `--max-temp`, `--wind` y `--rain` (0–100). Con `--units imperial` se convierten los valores iniciales y los argumentos de temperatura y viento se interpretan en °F y mph.

[Calidad del aire](https://openweathermap.org/api/air-pollution) informa la categoría de OpenWeather de 1 (buena) a 5 (muy mala), la hora UTC y las concentraciones en µg/m³. Estos tres comandos requieren red y acceso a la API correspondiente. El modo sin conexión se limita a observaciones actuales y comparaciones.

## Seguridad

El cliente verifica el certificado y el nombre del servidor, rechaza redirecciones y no imprime la URL completa. Cada petición dispone de 3 segundos para conectar dentro de un límite total de 10 segundos. La descarga se detiene al superar 256 KiB. Se validan el JSON, la longitud de la entrada, los tipos numéricos y los caracteres de control antes de mostrar los datos. No hay reintentos automáticos. Las pruebas locales usan respuestas simuladas y funcionan sin clave.

## Compilación y pruebas

Se requiere un compilador con soporte de C++23, CMake 3.25 o posterior y [vcpkg](https://learn.microsoft.com/vcpkg/get_started/get-started). Usa el commit indicado en `builtin-baseline` de `vcpkg.json` y ejecuta el bootstrap de vcpkg. Establece `VCPKG_ROOT` en su directorio. Desde Bash, en Linux x64 o macOS ARM64, ejecuta lo siguiente.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

En Windows utiliza PowerShell y Visual Studio 2022 o posterior con las herramientas C++.

```powershell
cmake -S . -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

## Distribución

El proyecto usa [SemVer](https://semver.org/lang/es/) para el contrato de la CLI y JSON. Actualiza `VERSION` y añade una entrada al inicio de [CHANGELOG.md](CHANGELOG.md) con el formato `## [X.Y.Z] - AAAA-MM-DD`. Valida con `python3 scripts/release.py`. Tras integrar el cambio en `main`, publica una etiqueta anotada `vX.Y.Z` en ese commit.

[GitHub Actions](https://github.com/stescobedo92/OpenWeatherPlace/actions/workflows/release.yml) compila y prueba en las tres plataformas. Solo el envío de una etiqueta estable coincidente publica una release con sus notas, archivos comprimidos e inventario de dependencias y sumas SHA-256. Las solicitudes de cambio, los envíos a main y la ejecución manual validan sin publicar.
