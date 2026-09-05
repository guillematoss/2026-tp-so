#include "core_ejecucion.h"
#include "core_base.h"
#include "core_registros.h"


uint32_t jid_actual;
t_reg registros;


void iniciar_ejecucion() {
    while(1){
        if(!esperar_jid()) {
            break;
        }

        ciclo_de_instruccion();
        enviar_contexto_actualizado();
    }
}

int esperar_jid() {

    Paquete paquete;
    if(!recibir_paquete(socket_plani, &paquete)) {
      log_error(logger, "## Error al recibir JID");
      liberar_paquete(&paquete);
      return -1;
    }
    
    
    jid_actual = buffer_leer_uint32(&paquete.payload);

    registros.pc = buffer_leer_uint32(&paquete.payload);
    registros.p0 = buffer_leer_uint32(&paquete.payload);
    registros.p1 = buffer_leer_uint32(&paquete.payload);
    registros.p2 = buffer_leer_uint32(&paquete.payload);
    registros.p3 = buffer_leer_uint32(&paquete.payload);
    registros.p4 = buffer_leer_uint32(&paquete.payload);
    registros.p5 = buffer_leer_uint32(&paquete.payload);
    registros.ax = buffer_leer_uint32(&paquete.payload);
    registros.bx = buffer_leer_uint32(&paquete.payload);
    registros.cx = buffer_leer_uint32(&paquete.payload);
    registros.dx = buffer_leer_uint32(&paquete.payload);

    liberar_paquete(&paquete);

    return jid_actual;
}

void solicitar_contexto() { 
    
}

void enviar_contexto_actualizado() {
    Paquete paquete;
    paquete.codigo_operacion = DEVOLVER_JOB;
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_uint32(&paquete.payload, MOTIVO_EXIT);
    
    buffer_agregar_uint32(&paquete.payload, registros.pc);
    buffer_agregar_uint32(&paquete.payload, registros.p0);
    buffer_agregar_uint32(&paquete.payload, registros.p1);
    buffer_agregar_uint32(&paquete.payload, registros.p2);
    buffer_agregar_uint32(&paquete.payload, registros.p3);
    buffer_agregar_uint32(&paquete.payload, registros.p4);
    buffer_agregar_uint32(&paquete.payload, registros.p5);
    buffer_agregar_uint32(&paquete.payload, registros.ax);
    buffer_agregar_uint32(&paquete.payload, registros.bx);
    buffer_agregar_uint32(&paquete.payload, registros.cx);
    buffer_agregar_uint32(&paquete.payload, registros.dx);

    liberar_paquete(&paquete);
}

void ciclo_de_instruccion() {
  int job_ejecutando = 1;

  while (job_ejecutando) {
    //char *instruccion = fetch()

    //t_instruccion instruccion_decodificada = decode(instruccion);

    //execute(instruccion_decodificada, jid_actual, &job_ejecutando);

    if (job_ejecutando) {
      //check_interrupt(jid_actual, &job_ejecutando);
    }
  }
}

void fetch() { 

}

void decode() {

}

void execute() {

}

void check_interrupt() {

}

