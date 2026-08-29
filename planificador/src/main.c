#include "plani_conexion.h"

//lucas(29/8): busco dejar el main lo mas limpio posible y dividir las tareas por responsabilidad
//ya que a la larga se va complicar darle seguimiento al codigo por su densidad

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("Uso: ./bin/planificador [Archivo Config]\n");
        return EXIT_FAILURE;
    }
    char *ruta_config = argv[1];

    inicializar_planificador(ruta_config);
    conectar_con_modulos();
    escuchar_cores();// bloquea aca para siempre

    finalizar_planificador();
    return 0;
}