#include "plani_algoritmo.h"

static algoritmo_planificacion algoritmo = ALGORITMO_FIFO; //lucas(2/9): le indico que por defecto use FIFO

void inicializar_algoritmos(void) {
    const char *configurado = configuracion.algoritmo_planificacion;
    //lucas(2/9): estuve buen rato pero el problema que tenia era que strcmp si por ejemplo ponele:
    //strcmp("RR","RR") me tiraba 0 diciendo que las cadenas son iguales, peeeero el if(0) me
    //lo toma como false por culpa de ese 0 y no se ejecutaba el if, por eso el ! para convertirlo a true
    if (!strcmp(configurado, "RR")) algoritmo = ALGORITMO_RR;
    else if (!strcmp(configurado, "HRRN")) algoritmo = ALGORITMO_HRRN;
    else algoritmo = ALGORITMO_FIFO;
    log_info(logger, "Algoritmo de planificacion de corto plazo: %s", nombre_del_algoritmo()); //lucas(2/9): cambiar despues a log_debug
}

algoritmo_planificacion algoritmo_actual(void) { 
    return algoritmo; 
}

const char *nombre_del_algoritmo(void) { //lucas(2/9): func aux para el debug con el log nomas
    switch (algoritmo) {
        case ALGORITMO_RR: return "RR";
        case ALGORITMO_HRRN: return "HRRN";
        default: return "FIFO";
    }
}
//aplicamos ahora si el hrrn
static t_job *elegir_por_hrrn(t_list *cola_ready) {
    t_job *elegido = NULL;
    double mejor_ratio = -1.0; //lucas(2/9): no tiene nada de especial, solo necesitaba un valor que cualquier
                            // candidatoo lo supere a la hora de comenzar, asi que cualquiera supera a un valor negativo

    for (int i = 0; i < list_size(cola_ready); i++) {
        t_job *candidato = list_get(cola_ready, i);

        int64_t ahora = temporal_gettime(candidato->estadisticas.tiempo_total_del_job);
        double espera = (double)(ahora - candidato->marca_de_llegada_a_ready);
        double estimacion;
            if (candidato->estimacion_de_rafaga > 0) {
                estimacion = candidato->estimacion_de_rafaga;
            } else { estimacion = 1.0;} //lucas(2/9): 1 por defecto, no podemos dejar que sea 0, te das cuenta por la formula de abajo incluso
        double ratio = (espera + estimacion) / estimacion; //lucas(2/9): ahora si aplicamos la formula

        log_info(logger, "## (%u) - Prioridad HRRN calculada: %.2f - Estimación próxima ráfaga: %.2f", candidato->jid, ratio, estimacion);

        if (ratio > mejor_ratio) { //lucas(2/9): cualquier candidato va a superar el -1
            mejor_ratio = ratio; //para usarlo en la siguiente iteraccion
            elegido = candidato; //yyy nos guardamos al candidato
        }
    }
    return elegido;
}

//lucas(2/9): basicamente del estado READY segun el enunciado, cualquiera que tome algo de ready
//aplicara alguno de los 3 algoritmos segun config (solo de new a ready es cola sin mas)
t_job *elegir_job_de_ready(t_list *cola_ready) {
    if (list_is_empty(cola_ready)) return NULL;
    if (algoritmo != ALGORITMO_HRRN) return list_remove(cola_ready, 0); //lucas(2/9):RR lo mismo que FIFO pero con quantum
    t_job *elegido = elegir_por_hrrn(cola_ready); //lucas(2/9): no nos queda d eotra que sea hrrn
    list_remove_element(cola_ready, elegido);
    return elegido;
} 

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~rafagas (HRRN) ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

void cerrar_rafaga(t_job *job) {
    if (algoritmo != ALGORITMO_HRRN) return;//lucas(4/9): no tendria sentido si no
    double rafaga_real = (double)(temporal_gettime(job->estadisticas.tiempo_total_del_job) - job->marca_de_inicio_de_rafaga);
    job->estimacion_de_rafaga = configuracion.alfa_hrrn * rafaga_real + (1.0 - configuracion.alfa_hrrn) * job->estimacion_de_rafaga;
}