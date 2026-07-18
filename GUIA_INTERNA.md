# Guía interna — CompilaPeroDaOverflow (SETEO PARA EL LABO)

Chuleta para dejar el TP corriendo el día de la evaluación. Rama de entrega:
**`segundo-intento`**. Todo lo demás (diseño, teoría) va en otro lado.

---

## 0. Preparar la máquina (una vez)

### Opción A (RECOMENDADA) — `so-deploy` con `deploy.sh`

Método rápido de Oco: clona y configura todo con un solo comando.

```bash
# 1) Configurar PuTTY: en la VM correr `ip a`, copiar la IP de la máquina
#    y ponerla en PuTTY para conectarte por SSH desde Windows.

# 2) Clonar los 3 repos (tp, pruebas, so-deploy). Tener el TOKEN de GitHub a mano
#    (GitHub → Settings → Developer settings → Personal access tokens, scope `repo`).
git clone https://github.com/sisoputnfrba/tp-2026-1c-CompilaPeroDaOverflow
git clone https://github.com/sisoputnfrba/plug-n-pray-pruebas
git clone <repo-de-so-deploy>

# 3) Correr el deploy: clona/actualiza dependencias y setea las IPs de todos
#    los módulos de una sola vez. Reemplazar cada IP_* por la IP real de la
#    máquina donde corre ese módulo (KM, Scheduler, sticks) según el reparto
#    del día.
cd so-deploy
./deploy.sh -d=utils -p=kernel_memory -p=kernel_scheduler -p=swap -p=io -p=cpu -p=memory_stick \
  -c=IP_KERNEL=<IP_DEL_SCHEDULER> \
  -c=IP_MEMORIA=<IP_DEL_KM> \
  -c=IP_MEMORY_STICK=<IP_DE_LOS_STICKS> \
  tp-2026-1c-CompilaPeroDaOverflow

# 4) Entrar al módulo que te toque, COMPILAR DE NUEVO por las dudas (el deploy
#    no siempre compila), y correr con la config que pida el ayudante.
#    OJO: revisar bien SCRIPTS_BASEPATH en el Kernel Memory — el deploy no
#    necesariamente lo ajusta a la ruta real de la máquina.
cd ../tp-2026-1c-CompilaPeroDaOverflow/<modulo>
make clean && make
```

> **Placeholders `<IP_...>`:** completar con las IPs reales del labo en el
> momento (correr `ip a` en cada máquina del reparto). El `deploy.sh` solo
> cubre `IP_KERNEL`, `IP_MEMORIA` e `IP_MEMORY_STICK` — **no** toca
> `SCRIPTS_BASEPATH`, `SWAP_FILE_PATH`, ni el algoritmo/estrategia de cada
> prueba. Esos se ajustan aparte (ver sección 2, Opción B, o sección 4 por
> prueba).

### Opción B (PLAN B) — si el deploy falla, algo quedó mal seteado, o hay que
### tocar un módulo suelto después de la Opción A

```bash
# Dependencias de la cátedra
git clone https://github.com/sisoputnfrba/so-commons-library
cd so-commons-library && make debug && make install && cd ..
sudo apt install -y libreadline-dev

# Clonar el repo (GitHub pide TOKEN como password, no la contraseña)
git clone https://github.com/sisoputnfrba/tp-2026-1c-CompilaPeroDaOverflow
cd tp-2026-1c-CompilaPeroDaOverflow
git checkout segundo-intento
git pull
```

> Si git da `Authentication failed`: `rm -f ~/.git-credentials` y reintentar el
> `pull` (usuario + token como password).

---

## 1. Compilar TODO

```bash
cd ~/tp-2026-1c-CompilaPeroDaOverflow
for m in utils memory_stick swap kernel_memory cpu kernel_scheduler io; do
    make -C $m clean && make -C $m || { echo "FALLÓ $m"; break; }
done
```

Warnings `_POSIX_C_SOURCE`, `es_syscall`, `usleep` → inofensivos, ignorar.

---

## 2. Ajustes por máquina — PLAN B manual

> Usar esto solo si `deploy.sh` (sección 0, Opción A) falló o no está
> disponible. Si el deploy salió bien, saltar directo a la sección 4.

El TP corre en varias máquinas; el ayudante puede redistribuir. **Cada quien edita
SOLO los configs de los módulos que corren en SU máquina.** Ejemplo de reparto:

```
Máquina A: Kernel Memory + IO        -> edita kernel_memory_*.config, io.config
Máquina B: Kernel Scheduler + SWAP   -> edita prueba_*.config, swap.config
Máquina C: CPU + Memory Sticks       -> edita cpu.config, stickN.config
```

Primero, cada uno anota la IP de SU máquina:
```bash
hostname -I
```

El campo de la IP del KM se llama `IP_MEMORIA` en todos los configs (cpu, swap,
stick, scheduler). Cada config apunta a la IP de la máquina donde corre su
dependencia, NO a la propia. Poné las IPs reales del labo en lugar de
`IP.DEL.KM` etc. Tras cada cambio, confirmar con el `grep` de al lado.

**Kernel Scheduler** (se conecta al KM):
```bash
sed -i 's/^IP_MEMORIA=.*/IP_MEMORIA=IP.DEL.KM/' kernel_scheduler/prueba_mediano_plazo.config
grep "IP_MEMORIA" kernel_scheduler/prueba_mediano_plazo.config      # confirmar
```
> Cambiá el nombre del `prueba_*.config` por el de la prueba que vayas a correr.

**CPU** (se conecta a KM, Scheduler y sticks — ojo: este config tiene ESPACIOS
alrededor del `=`):
```bash
sed -i 's/^IP_MEMORIA = .*/IP_MEMORIA = IP.DEL.KM/'                cpu/cpu.config
sed -i 's/^IP_KERNEL = .*/IP_KERNEL = IP.DEL.SCHEDULER/'          cpu/cpu.config
sed -i 's/^IP_MEMORY_STICK = .*/IP_MEMORY_STICK = IP.DE.LOS.STICKS/' cpu/cpu.config
grep "IP_" cpu/cpu.config                                          # confirmar los 3
```

**SWAP** (se conecta al KM):
```bash
sed -i 's/^IP_MEMORIA=.*/IP_MEMORIA=IP.DEL.KM/' swap/swap.config
grep "IP_MEMORIA" swap/swap.config                          # confirmar
```

**IO** (se conecta al Scheduler — su campo se llama `IP_KERNEL`):
```bash
sed -i 's/^IP_KERNEL=.*/IP_KERNEL=IP.DEL.SCHEDULER/' io/io.config
grep "IP_KERNEL" io/io.config                               # confirmar
```

**Memory Sticks** (se conectan al KM — hay que hacerlo en los 4):
```bash
for s in memory_stick/stick*.config; do
    sed -i 's/^IP_MEMORIA=.*/IP_MEMORIA=IP.DEL.KM/' "$s"
done
grep "IP_MEMORIA" memory_stick/stick*.config                # confirmar los 4
```

**Kernel Memory:** no tiene IPs que apunten a otros (todos se conectan a él). Solo
verificá que escuche en 8002: `grep PUERTO_ESCUCHA kernel_memory/kernel_memory_best.config`.

**Paths absolutos** (ajustar en la máquina del KM y del SWAP; en el labo NO es
`/home/utnso`):
```bash
sed -i 's#^SCRIPTS_BASEPATH=.*#SCRIPTS_BASEPATH=/RUTA/REAL/plug-n-pray-pruebas#' kernel_memory/kernel_memory_best.config
grep "SCRIPTS_BASEPATH" kernel_memory/kernel_memory_best.config
sed -i 's#^SWAP_FILE_PATH=.*#SWAP_FILE_PATH=/RUTA/REAL/swap_archivo.bin#' swap/swap.config
grep "SWAP_FILE_PATH" swap/swap.config
```

> Nota: algunos configs no tienen newline al final de la última línea. Si el campo
> a editar es el último del archivo, el `sed` funciona igual; solo verificá con el
> `grep`.

Puertos (fijos, no tocar salvo colisión): KM 8002, Scheduler 8001, sticks
8003/8004/8005/8006.

---

## 3. Orden de arranque (SIEMPRE este)

```
KM → Sticks → SWAP → Scheduler → IO → CPU
```

El **Scheduler va antes que IO y CPU** (se conectan a él). Si arranca la CPU sin
Scheduler, el KM tira `Handshake desconocido` y hay que reiniciar todo.

**Reset entre corridas** (matar zombies + limpiar swap):
```bash
pkill -f kernel_memory; pkill -f memory_stick; pkill -f swap
pkill -f "bin/io"; pkill -f "bin/cpu"; pkill -f kernel_scheduler
rm -f swap_archivo.bin
ps aux | grep -E "kernel_|memory_stick|bin/io|bin/cpu|swap" | grep -v grep  # vacío
```

---

## 4. PRUEBAS — copiar y pegar

Cada prueba: **una terminal por bloque**, todas desde
`~/tp-2026-1c-CompilaPeroDaOverflow`, en orden. Los `kernel_scheduler/prueba_*.config`
ya vienen con los valores correctos. El KM usa `kernel_memory_best.config`
(o `_worst` donde se indique).

> **OJO SEGMENT_MAX_SIZE:** el KM `best`/`worst` tiene `SEGMENT_MAX_SIZE=128`.
> Sirve para Base, Memoria, Mediano y Herencia. **Corto Plazo pide 256** → editar
> el config del KM antes de esa prueba (o tener uno aparte).

---

### 4.1 Prueba BASE — script `PLANI_PRE_0.prc` y después `MEMORIA_PRE_0.prc`
Sticks: **1× 256**. KM: BEST, SEGMENT_MAX_SIZE=128, INSTRUCTION_DELAY=250.

```bash
# KM
./kernel_memory/bin/kernel_memory kernel_memory/kernel_memory_best.config
# Stick (256)
./memory_stick/bin/memory_stick memory_stick/stick1.config 256
# SWAP
./swap/bin/swap swap/swap.config
# Scheduler
./kernel_scheduler/bin/kernel_scheduler kernel_scheduler/prueba_base.config PLANI_PRE_0.prc
# IO
./io/bin/io io/io.config STDOUT
./io/bin/io io/io.config STDIN
./io/bin/io io/io.config SLEEP
# CPU
./cpu/bin/cpu cpu/cpu.config 1
```
Después repetir con `MEMORIA_PRE_0.prc` en el comando del Scheduler.

---

### 4.2 Prueba CORTO PLAZO — script `PCP.prc`
Sticks: **1× 256**. KM: BEST, **SEGMENT_MAX_SIZE=256** (¡editar antes!).

```bash
# Editar el KM a 256 para esta prueba:
sed -i 's/SEGMENT_MAX_SIZE=128/SEGMENT_MAX_SIZE=256/' kernel_memory/kernel_memory_best.config
grep SEGMENT_MAX_SIZE kernel_memory/kernel_memory_best.config   # confirmar: debe decir 256

# KM
./kernel_memory/bin/kernel_memory kernel_memory/kernel_memory_best.config
# Stick (256)
./memory_stick/bin/memory_stick memory_stick/stick1.config 256
# SWAP
./swap/bin/swap swap/swap.config
# Scheduler
./kernel_scheduler/bin/kernel_scheduler kernel_scheduler/prueba_corto_plazo.config PCP.prc
# IO
./io/bin/io io/io.config STDOUT
./io/bin/io io/io.config STDIN
./io/bin/io io/io.config SLEEP
# CPU
./cpu/bin/cpu cpu/cpu.config 1

# Al terminar, volver el KM a 128:
sed -i 's/SEGMENT_MAX_SIZE=256/SEGMENT_MAX_SIZE=128/' kernel_memory/kernel_memory_best.config
grep SEGMENT_MAX_SIZE kernel_memory/kernel_memory_best.config   # confirmar: debe decir 128
```

---

### 4.3 Prueba MEMORIA — script `PLANI_MEM.prc` (correr BEST y WORST)
Sticks: **16, 32, 64, 128**. KM: SEGMENT_MAX_SIZE=128.

```bash
# --- Corrida 1: BEST ---
# KM
./kernel_memory/bin/kernel_memory kernel_memory/kernel_memory_best.config
# Stick 1 (16)
./memory_stick/bin/memory_stick memory_stick/stick1.config 16
# Stick 2 (32)
./memory_stick/bin/memory_stick memory_stick/stick2.config 32
# Stick 3 (64)
./memory_stick/bin/memory_stick memory_stick/stick3.config 64
# Stick 4 (128)
./memory_stick/bin/memory_stick memory_stick/stick4.config 128
# SWAP
./swap/bin/swap swap/swap.config
# Scheduler
./kernel_scheduler/bin/kernel_scheduler kernel_scheduler/prueba_memoria.config PLANI_MEM.prc
# IO
./io/bin/io io/io.config STDOUT
./io/bin/io io/io.config SLEEP
# CPU
./cpu/bin/cpu cpu/cpu.config 1

# --- Corrida 2: WORST (resetear primero, cambiar solo el KM) ---
# KM (worst)
./kernel_memory/bin/kernel_memory kernel_memory/kernel_memory_worst.config
# ...(mismos sticks, swap, scheduler, io, cpu)
```

---

### 4.4 Prueba MEDIANO PLAZO — script `PMP.prc`
Sticks: **16, 16, 32, 64**. KM: SEGMENT_MAX_SIZE=128. STDIN interactivo.

```bash
# KM
./kernel_memory/bin/kernel_memory kernel_memory/kernel_memory_best.config
# Stick 1 (16)
./memory_stick/bin/memory_stick memory_stick/stick1.config 16
# Stick 2 (16)
./memory_stick/bin/memory_stick memory_stick/stick2.config 16
# Stick 3 (32)
./memory_stick/bin/memory_stick memory_stick/stick3.config 32
# Stick 4 (64)
./memory_stick/bin/memory_stick memory_stick/stick4.config 64
# SWAP
./swap/bin/swap swap/swap.config
# Scheduler
./kernel_scheduler/bin/kernel_scheduler kernel_scheduler/prueba_mediano_plazo.config PMP.prc
# IO
./io/bin/io io/io.config STDOUT
./io/bin/io io/io.config STDIN
./io/bin/io io/io.config SLEEP
# CPU
./cpu/bin/cpu cpu/cpu.config 1
```
Ante cada `Ingrese N caracteres:` en la terminal del IO STDIN, tipear texto + Enter.

---

### 4.5 Prueba HERENCIA DE PRIORIDADES — script `PHP.prc`
Sticks: **16, 16**. KM: SEGMENT_MAX_SIZE=128. **1 CPU, 1 SLEEP.**

> **⚠️ Tener los scripts `.prc` actualizados** (del repo `plug-n-pray-pruebas`).
> Con scripts viejos la 2da herencia (`4 - 1`) no aparece. Verificar:
> `grep -A1 "PHP_2.prc 4" ~/plug-n-pray-pruebas/PHP.prc` → debe decir `SLEEP 10000`.

```bash
# KM
./kernel_memory/bin/kernel_memory kernel_memory/kernel_memory_best.config
# Stick 1 (16)
./memory_stick/bin/memory_stick memory_stick/stick1.config 16
# Stick 2 (16)
./memory_stick/bin/memory_stick memory_stick/stick2.config 16
# SWAP
./swap/bin/swap swap/swap.config
# Scheduler (con tee, para filtrar "Cambio de prioridad" en otra consola)
./kernel_scheduler/bin/kernel_scheduler kernel_scheduler/prueba_herencia.config PHP.prc | tee scheduler_herencia.log
# IO
./io/bin/io io/io.config STDOUT
./io/bin/io io/io.config STDIN
./io/bin/io io/io.config SLEEP
# CPU
./cpu/bin/cpu cpu/cpu.config 1

# En otra consola, seguir solo los cambios de prioridad en vivo:
tail -f scheduler_herencia.log | grep --line-buffered "Cambio de prioridad"
```

**Qué esperar (2 herencias completas, el orden exacto puede variar según tiempos):**
```
## (2) Cambio de prioridad: 4 - 1     (PID 9 espera MUTEX_2, lo tiene PID 2 → hereda)
## (1) Cambio de prioridad: 5 - 2     (PID 8 espera MUTEX_1, lo tiene PID 1 → hereda)
## (2) Cambio de prioridad: 1 - 4     (PID 2 suelta MUTEX_2, vuelve a su prioridad)
## (1) Cambio de prioridad: 2 - 5     (PID 1 suelta MUTEX_1, vuelve a su prioridad)
```
Los SLEEP largos (10s, 15s, 20s, 30s) hacen que tarde unos minutos entre una
herencia y otra: es normal, no está colgado. PID 1, 2, 8, 9 terminan en EXIT.
Quedan corriendo indefinidamente PID 3-7 (los `PHP_3`, loop infinito **a
propósito**). Esperar a que solo queden esos y cortar ahí — no terminan.

---

### 4.6 Prueba ESTABILIDAD GENERAL
Módulos y configs los indica el ayudante en el momento. No debe haber esperas
activas ni memory leaks (correr el KM con Valgrind si lo piden).

---

## 4.7 Race conditions y chequeos del labo

En el labo son varias máquinas en paralelo → pueden aparecer races que en local
no se veían (el KM es multihilo). Si hay comportamiento no-determinístico en el
labo, sospechar de una race antes que de un bug nuevo.

- Detectar races: `valgrind --tool=helgrind ./bin/modulo ...`
- Sin leaks (verifican con htop/Valgrind): `valgrind --leak-check=full ./kernel_memory/bin/kernel_memory ...` → `definitely lost: 0`. El "still reachable" de threads es normal.
- Sin esperas activas: ningún módulo con CPU al 100% sostenido en htop.

---

## 5. Troubleshooting rápido

| Síntoma | Causa | Solución |
|---|---|---|
| `Error en bind del puerto 800X` | stick repetido o zombie | usar `stickN.config` distinto / matar zombies |
| `Error al conectar a ...:8001` (IO/CPU) | Scheduler no arriba | levantar Scheduler antes |
| `Handshake desconocido` (KM) | CPU arrancó sin Scheduler | reset total y respetar orden |
| STDIN no responde | falta el IO STDIN | levantar `io STDIN` en su terminal |
| proceso en BLOCK para siempre | falta IO de ese tipo | levantar el IO del tipo que pide el script |
| `no se pudo leer el config` | nombre de config mal | usar los nombres reales (`kernel_memory_best.config`, etc.) |

---

## 6. Notas de config

- `SCRIPTS_BASEPATH` (KM) debe apuntar a la carpeta de los `.prc` (`plug-n-pray-pruebas`).
- Stick: tamaño = 2º argumento; puerto = `PUERTO_MEMORY_STICK` del config.
- `TAM_MAX_SEGMENTO` (CPU) debe coincidir con `SEGMENT_MAX_SIZE` (KM).
- Configs y `swap_archivo.bin` se ensucian en cada corrida → no commitear cambios locales.
