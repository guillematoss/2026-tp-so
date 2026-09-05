#include "plani_syscalls.h"
#include "plani_conexion.h"
#include "plani_corto_plazo.h"

bool atender_operacion_de_core(t_core_informacion *core, uint32_t id_core, op_code operacion, Buffer *pedido) {
    switch (operacion) {

    case DEVOLVER_JOB: { //lucas(4/9): pensandolo bien no es una syscall, pero fue
        uint32_t jid = buffer_leer_uint32(pedido);
        uint32_t motivo = buffer_leer_uint32(pedido);
        t_registros contexto;
        buffer_leer_registros(pedido, &contexto);
        t_job *job = core->job_en_ejecucion;
        if (job != NULL && job->jid == jid)
            manejar_devolucion(id_core, job, motivo, &contexto);
        break;
    }

    default:
        return false;
    }
    return true;
}