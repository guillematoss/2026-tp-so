#ifndef PLANI_SYSCALLS_H_
#define PLANI_SYSCALLS_H_

//lucas(4/9): plani_atencio lo dejare como medio de transporte y el despacho, en plani_syscall pondre la logica

#include "plani_core.h"
#include <utils/fragmentos.h>

//lucas(4/9): devuelve false si el op_code no se atiende, para que el q despache tire log
bool atender_operacion_de_core(t_core_informacion *core, uint32_t id_core, op_code operacion, Buffer *pedido);

#endif