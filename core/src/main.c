#include <utils/base.h>
#include "core_base.h"
#include "core_ejecucion.h"


int main(int argc, char* argv[]) {
    
    if(argc < 3){
        id_core = 1;
        config = iniciar_config("core_1.config");
    } else {
        id_core = atoi(argv[2]);
        config = iniciar_config(argv[1]);
    }

    char* nombre_log = string_from_format("core_%d.log", id_core);
    iniciar_logger(nombre_log, "Core", config);

    free(nombre_log);

    inicializar_core();

    iniciar_ejecucion();

    return 0;
}
