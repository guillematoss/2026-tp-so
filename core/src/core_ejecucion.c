#include "core_ejecucion.h"
#include "core_base.h"


uint32_t jid_actual;
t_registros registros;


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

    buffer_leer_registros(&paquete.payload, &registros);

    liberar_paquete(&paquete);

    return jid_actual;
}

void enviar_contexto_actualizado() {
    Paquete paquete;
    paquete.codigo_operacion = DEVOLVER_JOB;
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_uint32(&paquete.payload, MOTIVO_EXIT);
    
    buffer_agregar_registros(&paquete.payload, &registros);

    enviar_paquete(socket_plani, &paquete);

    liberar_paquete(&paquete);
}

void ciclo_de_instruccion() {
  int job_ejecutando = 1;

  while (job_ejecutando) {
    char *instruccion = fetch();
    
    t_instruccion instruccion_decodificada = decode(instruccion);

    execute(instruccion_decodificada, &job_ejecutando);

    if (job_ejecutando) {
      //check_interrupt(jid_actual, &job_ejecutando);
    }
  }
}

char* fetch() { 
  Paquete paquete;
  paquete.codigo_operacion = OBTENER_INSTRUCCION;
  buffer_agregar_uint32(&paquete.payload, jid_actual);
  buffer_agregar_uint32(&paquete.payload, registros.pc);

  log_info(logger, "## JID: %d - FETCH - Program Counter: %d", jid_actual, registros.pc);

  enviar_paquete(socket_placa, &paquete);

  liberar_paquete(&paquete);

  Paquete paquete_inst;
  recibir_paquete(socket_placa, &paquete_inst);

  if(paquete_inst.codigo_operacion != ENVIAR_INSTRUCCION) {
    log_error(logger, "## Error al obtener instruccion por parte de la placa");
    return NULL;
  }
  
  char *instruccion_recibida = buffer_leer_string(&paquete_inst.payload);
  char *instruccion = string_duplicate(instruccion_recibida);

  liberar_paquete(&paquete_inst);

  return instruccion;
}

t_instruccion decode(char *instruccion) {
  t_instruccion instruccion_decodificada;

  char **tokens = string_split(instruccion, " ");

  instruccion_decodificada.operacion = string_a_operacion(tokens[0]);

  instruccion_decodificada.parametros = list_create();

  for(int i=1; tokens[i] != NULL; i++) {
    list_add(instruccion_decodificada.parametros, string_duplicate(tokens[i]));
  }

  string_array_destroy(tokens);

  return instruccion_decodificada;
}

t_op string_a_operacion(char *opcode) {
    if (strcmp(opcode, "NOOP") == 0) return OP_NOOP;
    if (strcmp(opcode, "EXIT") == 0) return OP_EXIT;
    if (strcmp(opcode, "SET") == 0) return OP_SET;
    if (strcmp(opcode, "SUM") == 0) return OP_SUM;
    if (strcmp(opcode, "SUB") == 0) return OP_SUB;
    if (strcmp(opcode, "JNZ") == 0) return OP_JNZ;
    if (strcmp(opcode, "FORWARD") == 0) return OP_FORWARD;
    if (strcmp(opcode, "BACKWARD") == 0) return OP_BACKWARD;
    if (strcmp(opcode, "UPDATE") == 0) return OP_UPDATE;
    if (strcmp(opcode, "ALLOC") == 0) return OP_ALLOC;
    if (strcmp(opcode, "FREE") == 0) return OP_FREE;
    if (strcmp(opcode, "LOAD_BATCH") == 0) return OP_LOAD_BATCH;
    if (strcmp(opcode, "LABEL") == 0) return OP_LABEL;
    if (strcmp(opcode, "REPORT") == 0) return OP_REPORT;
    if (strcmp(opcode, "SAVE_CHECKPOINT") == 0) return OP_SAVE_CHECKPOINT;
    if (strcmp(opcode, "LOAD_CHECKPOINT") == 0) return OP_LOAD_CHECKPOINT;
    if (strcmp(opcode, "DELETE_CHECKPOINT") == 0) return OP_DELETE_CHECKPOINT;
    if (strcmp(opcode, "INIT_JOB") == 0) return OP_INIT_JOB;

    log_error(logger, "## Operacion desconocida: %s", opcode);
    return OP_EXIT;
}

void execute(t_instruccion instruccion, int *job_ejecutando) {
  switch (instruccion.operacion) {
    case OP_NOOP: {
      log_instruccion_ejecutada("NOOP", instruccion);
      registros.pc++;
      break;
    }
    case OP_EXIT: {
      log_instruccion_ejecutada("EXIT", instruccion);
      job_ejecutando = 0;
      registros.pc++;
      break;
    }
    case OP_SET: {
      log_instruccion_ejecutada("SET", instruccion);
      op_set(instruccion.parametros);
      registros.pc++;  
      break;
    }
    case OP_SUM: {
      log_instruccion_ejecutada("SUM", instruccion);
      op_sum(instruccion.parametros);
      registros.pc++;  
      break;
    }
    case OP_SUB: {
      log_instruccion_ejecutada("SUB", instruccion);
      op_sub(instruccion.parametros);
      registros.pc++;  
      break;
    }
    case OP_JNZ: {
      log_instruccion_ejecutada("JNZ", instruccion);
      op_jnz(instruccion.parametros);
      break;
    }
    case OP_FORWARD: {
      log_instruccion_ejecutada("FORWARD", instruccion);
      break;
    }
    case OP_BACKWARD: {
      log_instruccion_ejecutada("BACKWARD", instruccion);
      break;
    }
    case OP_UPDATE: {
      log_instruccion_ejecutada("UPDATE", instruccion);
      break;
    }
    case OP_ALLOC: {
      log_instruccion_ejecutada("ALLOC", instruccion);
      break;
    }
    case OP_FREE: {
      log_instruccion_ejecutada("FREE", instruccion);
      break;
    }
    case OP_LOAD_BATCH: {
      log_instruccion_ejecutada("LOAD_BATCH", instruccion);
      break;
    }
    case OP_LABEL: {
      log_instruccion_ejecutada("LABEL", instruccion);
      break;
    }
    case OP_REPORT: {
      log_instruccion_ejecutada("REPORT", instruccion);
      break;
    }
    case OP_SAVE_CHECKPOINT: {
      log_instruccion_ejecutada("SAVE_CHECKPOINT", instruccion);
      break;
    }
    case OP_LOAD_CHECKPOINT: {
      log_instruccion_ejecutada("LOAD_CHECKPOINT", instruccion);
      break;
    }
    case OP_DELETE_CHECKPOINT: {
      log_instruccion_ejecutada("DELETE_CHECKPOINT", instruccion);
      break;
    }
    case OP_INIT_JOB: {
      log_instruccion_ejecutada("INIT_JOB", instruccion);
      break;
    }
  }
}

void check_interrupt() {

}


char *parametros_a_string(t_list *parametros) {
    char *resultado = string_new();

    for (int i = 0; i < list_size(parametros); i++) {
        char *parametro = list_get(parametros, i);
        string_append(&resultado, parametro);
        if (i < list_size(parametros) - 1) {
            string_append(&resultado, " ");
        }
    }
    return resultado;
}

void log_instruccion_ejecutada(char *operacion ,t_instruccion instruccion) {
    char *params_str = parametros_a_string(instruccion.parametros);

    log_info(logger, "## JID: %d - Ejecutando: %s - %s",
              jid_actual,
              operacion,
              params_str);

    free(params_str);
}