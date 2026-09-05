#ifndef PLANI_CONEXION_H_
#define PLANI_CONEXION_H_
#include "plani_base.h"
#include "plani_core.h"

void conectar_con_modulos(void);
void escuchar_cores(void);

//~~~~~~~~~~~~~~~~~ envio al socket de datos de un core (claro con su mutex)~~~~~~~~~~~~
bool enviar_a_core(t_core_informacion *core, Paquete *paquete);
void enviar_interrupcion_a_core(t_core_informacion *core);

//~~~~~~~~ operaciones puntuales sobre la placa en si ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
bool solicitar_crear_job_en_placa(uint32_t jid, const char *archivo);
void avisar_finalizacion_a_placa(uint32_t jid);

bool consultar_a_placa(Paquete *pedido, Paquete *respuesta);
void avisar_a_placa(Paquete *aviso);

#endif