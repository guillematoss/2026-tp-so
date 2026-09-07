#ifndef PLACA_MEM_USUARIO_H_
#define PLACA_MEM_USUARIO_H_

#include "placa_base.h"

void memoria_usuario_inicializar(void); //antes de acptar conexiones
void memoria_usuario_destruir(void);
bool memoria_usuario_crear_job(uint32_t jid);
#endif