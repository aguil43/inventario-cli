# Inventario CLI

Gestor de inventario de equipos, usuarios y departamentos en terminal (Windows, C++17 + SQLite3).

## Características

- **Interfaz CLI híbrida** en terminal con barra superior de estado, zona de historial desplazable (`PgUp`/`PgDn`), prompt fijo en la parte inferior e historial de comandos (`↑`/`↓`).
- **Comandos con flags** (`device`, `users`, `dept`, `status`, `help`, `clear`, `exit`) y **atajos de teclado** (`F1`–`F6`, `ESC`).
- **Base de datos SQLite3** (`db/company.sqlite3`) con creación y migración automática del esquema:
  - `department`: departamentos de la empresa.
  - `users`: usuarios con nombre, correo, MS Teams, departamento, `adUser` único y `password` almacenada con hash SHA-256 (captura oculta con `*`).
  - `devices`: equipos con estado (`0=Baja`, `1=Activo`, `2=Disponible`, `3=En reparación`), marca, modelo, número de serie único, CPU, RAM, almacenamiento, SO y usuario asignado (opcional).
- **Modo rápido por argumentos** para consultas directas desde la terminal sin abrir la interfaz interactiva.

## Requisitos

- Windows con **g++ (MinGW-w64 / MSYS2)** con soporte C++17.
- `libs/sqlite3.dll` (incluida en la carpeta `libs/`).

## Compilar

Desde la raíz del proyecto en PowerShell:

```powershell
.\build.ps1
```

Esto compila `bin\main.exe` y copia `libs\sqlite3.dll` a `bin\sqlite3.dll`.

## Ejecutar

### Modo interactivo (TUI + comandos)

```powershell
.\bin\main.exe
```

### Modo consulta rápida

```powershell
.\bin\main.exe --help
.\bin\main.exe status
.\bin\main.exe dept -list
.\bin\main.exe users -list
.\bin\main.exe device -list
.\bin\main.exe device -list disponible
.\bin\main.exe device -search Dell
```

## Comandos principales (en modo interactivo)

| Entidad | Comandos |
| :--- | :--- |
| **General** | `help`, `status` / `stats` / `db`, `clear`, `exit` |
| **Departamentos** | `dept -add [nombre]`, `dept -list`, `dept -search [termino]`, `dept -change [id]`, `dept -remove [id]`, `dept -?` |
| **Usuarios** | `users -add [adUser]`, `users -list`, `users -search [termino]`, `users -change [adUser\|id] [*\|x]`, `users -remove [adUser\|id]`, `users -?` |
| **Equipos** | `device -add [serial]`, `device -list [estado]`, `device -search [termino]`, `device -change [serial\|id]`, `device -remove [serial\|id]`, `device -?` |

> En `users -change [adUser|id] [*|x]`: usa `*` para cambiar contraseña o `x` para conservarla.

## Atajos de teclado

- `F1`: Registrar en la entidad activa
- `F2`: Modificar en la entidad activa
- `F3`: Buscar en la entidad activa
- `F4`: Cambiar entidad activa a **Equipos**
- `F5`: Cambiar entidad activa a **Usuarios**
- `F6`: Cambiar entidad activa a **Departamentos**
- `↑` / `↓`: Navegar historial de comandos
- `PgUp` / `PgDn`: Desplazar salida en pantalla
- `ESC`: Cancelar formulario actual o salir de la aplicación
