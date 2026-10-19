#include "plani_conexion.h"
#include "plani_cola.h"
#include "plani_core.h"
#include "plani_algoritmo.h"
#include "plani_largo_plazo.h"
#include "plani_corto_plazo.h"
#include "plani_servicios.h"

//lucas(29/8): busco dejar el main lo mas limpio posible y dividir las tareas por responsabilidad
//ya que a la larga se va complicar darle seguimiento al codigo por su densidad

int main(int argc, char **argv) {
    if (argc < 3) {
        printf("Uso: ./bin/planificador [Archivo Config] [Path Job Inicial]\n");
        return EXIT_FAILURE;
    }
    char *ruta_config = argv[1];
    char *job_inicial = argv[2];

    inicializar_planificador(ruta_config);
    inicializar_colas();
    iniciar_servicios(); //lucas(18/10): segun lei es para colas, semadoros e hilos de loader, laber y el logger
    inicializar_cores();
    inicializar_algoritmos();
    conectar_con_modulos();
    iniciar_hilo_planificador();
    //el Job inicial llega por parametro y es el JID 0 del sistema
    agregar_a_new(crear_job(proximo_jid(), job_inicial));
    escuchar_cores();// bloquea aca para siempre

    finalizar_planificador();
    return 0;
}