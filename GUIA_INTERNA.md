# Guía interna — CompilaPeroDaOverflow

Guía práctica para levantar, probar y defender el TP. No reemplaza al enunciado
ni al README de la cátedra; es nuestra chuleta de grupo.

---

## Arquitectura y orden de arranque

Las flechas del enunciado indican dependencias. El orden en que hay que levantar
los módulos (cada uno espera que el anterior esté escuchando):

```
1. Kernel Memory      (escucha en 8002)   -> todos se conectan acá
2. Memory Stick(s)    (escuchan en 8003+) -> se conectan al KM
3. SWAP                                    -> se conecta al KM
4. Kernel Scheduler   (escucha en 8001)   -> se conecta al KM
5. IO (uno por tipo)                       -> se conecta al Scheduler Y al KM
6. CPU                                     -> se conecta al Scheduler, KM y sticks
```

Regla de oro: **si un módulo no encuentra su puerto, es porque el de arriba no
está levantado, o quedó un proceso zombie de una corrida anterior.** Ante el
`Error en bind`, matá todo (`pkill -9 -f kernel_memory` etc.) y reintentá.

---

## Dependencias (una sola vez por máquina)

```bash
git clone https://github.com/sisoputnfrba/so-commons-library
cd so-commons-library && make debug && make install
sudo apt install libreadline-dev
```

---

## Compilar

Cada módulo se compila solo, desde su carpeta:

```bash
cd ~/tp-2026-1c-CompilaPeroDaOverflow
for m in utils memory_stick swap kernel_memory cpu kernel_scheduler io; do
    make -C $m clean && make -C $m || { echo "FALLÓ $m"; break; }
done
```

> Si tocaste `utils/src/utils/protocolo.h` (protocolo compartido), recompilá
> **todos** los módulos: cada uno buildea su propia copia de `utils`.

Los warnings de `_POSIX_C_SOURCE redefined` y `usleep implicit declaration` son
inofensivos y preexistentes.

---

## Arranque manual (una terminal por módulo)

```bash
# T1  Kernel Memory
cd ~/tp-2026-1c-CompilaPeroDaOverflow/kernel_memory && ./bin/kernel_memory kernel_memory.config

# T2  Memory Stick (el 2do argumento es el tamaño en bytes)
cd ~/tp-2026-1c-CompilaPeroDaOverflow/memory_stick && ./bin/memory_stick stick1.config 128

# T3  SWAP
cd ~/tp-2026-1c-CompilaPeroDaOverflow/swap && ./bin/swap swap.config

# T4  Kernel Scheduler (2do argumento: el .prc del proceso inicial / PID 0)
cd ~/tp-2026-1c-CompilaPeroDaOverflow/kernel_scheduler && ./bin/kernel_scheduler kernel_scheduler.config MI_PRUEBA.prc

# T5..  IO — UNO POR CADA TIPO que use el script (STDIN / STDOUT / SLEEP)
cd ~/tp-2026-1c-CompilaPeroDaOverflow/io && ./bin/io io.config STDOUT
cd ~/tp-2026-1c-CompilaPeroDaOverflow/io && ./bin/io io.config STDIN
cd ~/tp-2026-1c-CompilaPeroDaOverflow/io && ./bin/io io.config SLEEP

# Tn  CPU (2do argumento: el identificador)
cd ~/tp-2026-1c-CompilaPeroDaOverflow/cpu && ./bin/cpu cpu.config 1
```

**Importante sobre IO:** hay que levantar un módulo por cada *tipo* de IO que
aparezca en el script. El Scheduler rutea cada pedido al módulo del tipo
correcto. Si el script hace un `STDOUT` y no hay un IO `STDOUT` levantado, el
proceso queda en BLOCK esperando (verás en el log del Scheduler
`No hay módulo IO tipo STDOUT conectado`).

---

## Scripts lanzadores (automatizan el arranque en background)

- `correr_prueba.sh <ARCHIVO.prc>` — prueba genérica (memoria, IO sin STDIN).
  Levanta 4 sticks + IO STDOUT + SLEEP. Usa `stop` para frenar todo.
- `correr_suspension.sh` — prueba de suspensión/SWAP con `SUSPENSION_TIMEOUT`
  corto. Mata zombies al arrancar.

> **STDIN no funciona en background** (necesita teclado). Para probar STDIN,
> levantá los módulos a mano y corré el IO `STDIN` en su propia terminal.

---

## Pruebas validadas

### Prueba Memoria
Circuito completo de segmentación: creación de procesos y segmentos,
Best/Worst Fit, MOV_IN/MOV_OUT, compactación en dos fases y EXIT.
```bash
./correr_prueba.sh PLANI_MEM.prc
```

### IO STDOUT + SLEEP (automática)
`IO_STDOUT.prc`: escribe un byte con MOV_OUT, lo imprime por STDOUT, hace SLEEP.
```bash
./correr_prueba.sh IO_STDOUT.prc
# Verificar:
grep "PID" ~/out_io_stdout.txt   # ## PID: 0 - H
grep "PID" ~/out_io_sleep.txt    # Haciendo sleep por 1500 ms
```

### IO STDIN <-> STDOUT (interactiva, a mano)
`IO_TEST.prc`: lee texto del usuario (STDIN), lo guarda en memoria y lo imprime
(STDOUT). Levantar a mano; tipear en la terminal del IO STDIN. Round-trip: lo
que tipeás tiene que salir por STDOUT.

### Suspensión / SWAP
`SUSP_TEST.prc`: escribe un dato, se suspende durante un SLEEP largo (segmento ->
SWAP), se des-suspende (SWAP -> memoria) y lee el dato de vuelta.
```bash
./correr_suspension.sh
sleep 10
grep -iE "Suspendido|Des-suspendido" ~/out_km.txt
grep -iE "liberado" ~/out_swap.txt        # "Bloque N liberado" = no hay leak
grep "PID" ~/out_io_stdout.txt            # el dato sobrevivió el round-trip
```

---

## Configs (¡ojo con esto!)

Los `.config` y `swap/swap_archivo.bin` **no deberían estar versionados**: cada
corrida los modifica y ensucian el `git status` (además de pisarle los valores a
los compañeros). Sugerido: sacarlos del tracking y agregar un `.gitignore`.

```bash
git rm --cached kernel_memory/kernel_memory.config kernel_scheduler/kernel_scheduler.config \
                memory_stick/stick*.config swap/swap.config swap/swap_archivo.bin
cat >> .gitignore <<'EOF'
# runtime / configs locales
**/bin/
**/obj/
**/*.log
swap/swap_archivo.bin
*.save
EOF
```

Campos clave por módulo:
- **kernel_memory:** `SEGMENT_MAX_SIZE`, `ALLOCATION_STRATEGY` (BEST/WORST),
  `INSTRUCTION_DELAY`, `COMPACTION_DELAY`, `SCRIPTS_BASEPATH`.
- **kernel_scheduler:** `PLANIFICATION_ALGORITHM` (FIFO/RR/CMN), `RR_QUANTUM`,
  `SUSPENSION_TIMEOUT`.
- **cpu:** `TAM_MAX_SEGMENTO` (¡tiene que coincidir con `SEGMENT_MAX_SIZE` del KM!).
- **swap:** `SWAP_FILE_PATH`, `SWAP_FILE_SIZE`, `BLOCK_SIZE`.

---

## Decisiones de diseño (para el coloquio)

Resumen de decisiones no triviales, con el "por qué". El profe pregunta esto.

**Dos conexiones Scheduler <-> Kernel Memory.**
Una request-response (el Scheduler pide, el KM responde: crear segmento, etc.) y
otra de notificaciones que **inicia el KM** (compactación, memoria corrupta,
memoria disponible). Separarlas evita que una respuesta se mezcle con una
notificación asincrónica en el mismo socket.

**La CPU traduce lógica -> física; el KM no re-traduce.**
La MMU vive en la CPU. Cuando el KM recibe un pedido de lectura/escritura, la
dirección ya es física. Traducir dos veces daba direcciones corruptas.

**IO habla directo con Memoria (no vía Scheduler).**
El enunciado permite ambos. Elegimos que el IO tenga su propia conexión al KM:
el Scheduler solo le pasa `[pid][tamaño][dir_física]` y el IO hace la
lectura/escritura contra el KM. Menos saltos y menos estado en el Scheduler.

**El Scheduler rutea IO por tipo.**
Cada módulo IO le informa su tipo (STDIN/STDOUT/SLEEP) al conectarse. El
Scheduler guarda los IO por tipo y rutea cada syscall al correcto. Sin esto, un
pedido podía caer en un IO de otro tipo y colgar el proceso.

**Compactación en dos fases.**
Fase 1: leer todos los segmentos a RAM y calcular destinos. Fase 2: escribir.
Si se moviera de a uno, un segmento podría pisar a otro todavía no leído.

**Administración del SWAP en el KM.**
El KM decide qué bloque usa cada segmento; el SWAP solo lee/escribe/libera
bloques. Al des-suspender o finalizar un proceso, el KM libera explícitamente
sus bloques (`SWAP_LIBERAR_BLOQUE`) para que no se filtre espacio de SWAP.

**Tres disparadores de des-suspensión.**
Se intenta des-suspender procesos ante: (1) stick nuevo, (2) liberación de
memoria (MEM_FREE / fin de proceso), (3) fin de compactación. Además, cuando un
proceso suspendido termina su IO, se intenta de una (su memoria ya está libre).

---

## Tags de checkpoint

```bash
git tag -a checkpoint-{n} -m "Checkpoint {n}"
git push origin checkpoint-{n}
```
