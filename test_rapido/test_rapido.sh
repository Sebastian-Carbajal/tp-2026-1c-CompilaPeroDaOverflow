#!/bin/bash

# ==========================================
# Script a medida para FIFO y RR (Rutas Locales)
# ==========================================

GREEN='\033[0;32m'
RED='\033[0;31m'
NC='\033[0m'

ALGORITMO=${1:-fifo}
ALGORITMO=$(echo "$ALGORITMO" | tr '[:upper:]' '[:lower:]')

echo "Matando zombies..."
killall -9 kernel_memory kernel_scheduler cpu io 2>/dev/null
sleep 1

rm -f kernel_scheduler/kernel_scheduler.log

echo "Levantando Kernel Memory..."
./kernel_memory/bin/kernel_memory ./kernel_memory/kernel_memory.config &
PID_KM=$!
sleep 2

echo "Levantando IO..."
./io/bin/io ./io/io.config STDOUT &
PID_IO=$!
sleep 1

if [ "$ALGORITMO" == "rr" ]; then
    echo "Levantando Kernel Scheduler (ROUND ROBIN)..."
    CONFIG_FILE="./kernel_scheduler/scheduler_rr.config"
else
    echo "Levantando Kernel Scheduler (FIFO)..."
    CONFIG_FILE="./kernel_scheduler/scheduler_fifo.config"
fi

# Aca lee el archivo prueba.pseudo que creamos en la raiz
./kernel_scheduler/bin/kernel_scheduler "$CONFIG_FILE" ./test_rapido/prueba.pseudo &
PID_KS=$!
sleep 2

echo "Levantando CPU..."
./cpu/bin/cpu ./cpu/cpu.config 1 &
PID_CPU=$!

echo "Esperando 10 segundos a que la magia ocurra..."
sleep 10

echo "Apagando el sistema..."
kill $PID_CPU $PID_KS $PID_IO $PID_KM 2>/dev/null
wait 2>/dev/null

# ==========================================
# Verificación de Logs
# ==========================================
echo -e "\n=== RESULTADOS DEL TEST (${ALGORITMO^^}) ==="
LOG_KS="kernel_scheduler/kernel_scheduler.log"

if [ ! -f "$LOG_KS" ]; then
    echo -e "${RED}[ERROR] No se generó el archivo $LOG_KS${NC}"
    exit 1
fi

verificar() {
    local mensaje="$1"
    local patron="$2"
    if grep -qE "$patron" "$LOG_KS"; then
        echo -e "${GREEN}[OK]${NC} $mensaje"
    else
        echo -e "${RED}[FAIL]${NC} $mensaje (Falta el log: '$patron')"
    fi
}

verificar "Proceso creado (NEW)" "Estado: NEW"
verificar "Pasa a READY" "Pasa del estado NEW al estado READY"
verificar "Pasa a EXEC" "Pasa del estado READY al estado EXEC"

if [ "$ALGORITMO" == "rr" ]; then
    verificar "Desalojo por Quantum (RR)" "Fin de Quantum|Fin de quantum|desalojado por quantum"
fi

verificar "Proceso finalizado" "finalizó su ejecución"

echo -e "\n¡Fin del test! Revisá kernel_scheduler/kernel_scheduler.log para ver el detalle."