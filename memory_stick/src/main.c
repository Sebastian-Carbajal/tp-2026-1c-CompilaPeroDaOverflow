#include <utils/hello.h>
#include "memory_stick_main.h"

t_log* logger_memory_stick;
t_config* config_memory_stick;

int main(int argc, char* argv[]) {
  
  if(argc < Cantidad_Minima_Parametros){
    fprintf(stderr, "Error: Uso correcto: %s [Config] [Tamanio]\n", argv[0]);
    return EXIT_FAILURE
  } // Valido que se ingresen correctamente los parametros

    

    return 0;
}
