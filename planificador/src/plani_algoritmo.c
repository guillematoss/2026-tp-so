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

/* lucas(2/9): PENDIENTE, lo seguire trabajando despues
t_job *elegir_job_de_ready(t_list *cola_ready) {
    if (list_is_empty(cola_ready)) return NULL;
    if (algoritmo != ALGORITMO_HRRN) return list_remove(cola_ready, 0); //lucas(2/9):RR lo mismo que FIFO pero con quantum

} */