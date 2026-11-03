#include "placa_consola.h"
#include "placa_mem_usuario.h"
#include "placa_offload.h"
#include <readline/readline.h>
#include <readline/history.h>


static void comando_info(void){

    t_stats_memoria stats;
    memoria_usuario_obtener_stats(&stats);

    uint32_t offload_ocupados = 0, offload_totales =0;
    offload_obtener_ocupacion(&offload_ocupados, &offload_totales);

    uint32_t marcos_ocupados= stats.marcos_totales - stats.marcos_libres; 
    double porc_memoria = (double)marcos_ocupados * 100.00 / stats.marcos_totales;
    double porc_offload = (double)offload_ocupados * 100.00 / offload_totales;

    printf("Memoria ocupada: %.2f%% (%u/%u marcos)\n", porc_memoria, marcos_ocupados, stats.marcos_totales);
    printf("Offload ocupado: %.2f%% (%u/%u slots)\n", porc_offload, offload_ocupados, offload_totales);
    printf("Frames -> Libres: %u | Lockeados: %u | Totales: %u\n", stats.marcos_libres, stats.marcos_lockeados, stats.marcos_totales);
    printf("Jobs actuales: %u\n", stats.cantidad_jobs);
}

static  void imprimir_job(uint32_t jid, uint32_t paginas_residentes, uint32_t paginas_totales){
    printf("JID: %u | Paginas residentes: %u | Paginas totales: %u\n", jid, paginas_residentes, paginas_totales);
}

static void comando_tls(void) {
    printf("Listado de Jobs registrados:\n");
    memoria_usuario_listar_jobs(imprimir_job);
}

void *iniciar_consola(void *arg){

    while  (true){
        char *linea = readline("placa> ");
        if (linea == NULL){
            break;
        }
        
        char *cmd = strtok(linea, " \t\r\n");

        if(cmd != NULL){

            add_history(cmd);

            if(strcmp(cmd, "INFO") == 0){

                comando_info();

            } else if (strcmp(cmd, "TLS") == 0 ){

                comando_tls();

            } else {
                printf("Comando desconocido. Comandos validos: INFO, TLS\n");
            }
        }

        free(linea);
    }
    return NULL;
}