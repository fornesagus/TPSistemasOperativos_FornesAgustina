#include "kernel_scheduler.h"
#include "planificacion.h"
#include "syscalls_io.h"
#include "mutex_KS.h"

void manejar_init_proc(t_cpu *cpu)

{

    t_pcb *pcb_actual = cpu->pcb_ejecutando;



    if (pcb_actual == NULL)

    {

        log_error(logger, "CPU %d envió INIT_PROC pero no tiene PCB ejecutando", cpu->id_cpu);

        return;

    }



    // El paquete que manda CPU debería tener: [path_nuevo_proceso, prioridad]

    t_list *valores = recibir_paquete(cpu->socket_dispatch);



    if (list_size(valores) < 2)

    {

        log_error(logger, "INIT_PROC inválido: faltan parámetros");

        list_destroy_and_destroy_elements(valores, free);

        return;

    }



    char *path_nuevo = strdup((char *)list_get(valores, 1));

    int prioridad = *((int *)list_get(valores, 2));



    log_info(logger, "## (%d) - Solicitó syscall: INIT_PROC", pcb_actual->pid);



    t_pcb *nuevo_pcb = crear_pcb(path_nuevo, prioridad);



    log_info(logger,

             "## (%d) Se crea el proceso - Estado: NEW",

             nuevo_pcb->pid);



    avisar_creacion_proceso_a_memoria(nuevo_pcb);



    pthread_mutex_lock(&mutex_new);

    queue_push(cola_new, nuevo_pcb);

    pthread_mutex_unlock(&mutex_new);



    sem_post(&sem_procesos_new);



    free(path_nuevo);

    list_destroy_and_destroy_elements(valores, free);



    // INIT_PROC crea otro proceso, pero el proceso actual NO se bloquea ni finaliza. La CPU debería seguir ejecutando el proceso actual.

}



void manejar_exit(t_cpu *cpu)

{

    t_pcb *pcb = cpu->pcb_ejecutando;



    // CPU manda un paquete junto con el opcode de EXIT. No lo usamos pero hay que "consumirlo" para no dejar basura en el socket



    t_list *valores = recibir_paquete(cpu->socket_dispatch);

    list_destroy_and_destroy_elements(valores, free);



    if (pcb == NULL)

    {

        log_error(logger, "CPU %d aviso EXIT pero no tenia PCB ejecutando", cpu->id_cpu);

        return;

    }



    log_info(logger, "## (%d) - Solicitó syscall: EXIT", pcb->pid);



    cambiar_estado(pcb, EXIT);



    pthread_mutex_lock(&mutex_exit);

    queue_push(cola_exit, pcb);

    pthread_mutex_unlock(&mutex_exit);



    log_info(logger, "## (%d) finalizó su ejecución con motivo de SUCCESS", pcb->pid);



    liberar_cpu(cpu);

}



void manejar_quantum_completo(t_cpu *cpu)

{

    t_pcb *pcb = cpu->pcb_ejecutando;



    // CPU devuelve un paquete cuando fue interrumpida por quantum: [pid, motivo_interrupcion]

    t_list *valores = recibir_paquete(cpu->socket_dispatch);



    if (list_size(valores) >= 2)

    {

        int pid_recibido = *((int *)list_get(valores, 0));

        int motivo = *((int *)list_get(valores, 1));



        log_debug(logger,

                  "CPU %d devolvio PID %d por interrupcion. Motivo: %d",

                  cpu->id_cpu,

                  pid_recibido,

                  motivo);

    }



    list_destroy_and_destroy_elements(valores, free);



    if (pcb == NULL)

    {

        log_error(logger, "CPU %d aviso fin de Quantum pero no tenia PCB ejecutando", cpu->id_cpu);

        return;

    }



    log_info(logger, "## (%d) - Desalojado por fin de quantum", pcb->pid);



    cambiar_estado(pcb, READY);



    pthread_mutex_lock(&mutex_ready);

    queue_push(cola_ready, pcb);

    pthread_mutex_unlock(&mutex_ready);



    liberar_cpu(cpu);



    sem_post(&sem_procesos_ready);

}



void manejar_io_desde_cpu(t_cpu *cpu)

{

    t_pcb *pcb = cpu->pcb_ejecutando;



    if (pcb == NULL)

    {

        log_error(logger, "CPU %d pidio IO pero no tenia PCB ejecutando", cpu->id_cpu);

        return;

    }



    log_info(logger, "## (%d) - Solicito syscall: IO", pcb->pid);



    cambiar_estado(pcb, BLOCK);



    pthread_mutex_lock(&mutex_block);

    queue_push(cola_block, pcb);

    pthread_mutex_unlock(&mutex_block);



    liberar_cpu(cpu);

}











// ## esto hace BLOCK → READY

void finalizar_io(t_io_kernel *io)

{

    if (io == NULL)

    {

        log_error(logger, "Se intentó finalizar una IO nula");

        return;

    }



    t_pcb *pcb = io->pcb_bloqueado;



    if (pcb == NULL)

    {

        log_error(logger, "La IO finalizó pero no tenía PCB bloqueado asociado");

        io->libre = true;

        return;

    }



    log_info(logger, "## (%d) finalizó IO y pasa a READY", pcb->pid);



    cambiar_estado(pcb, READY);



    pthread_mutex_lock(&mutex_ready);

    queue_push(cola_ready, pcb);

    pthread_mutex_unlock(&mutex_ready);



    io->pcb_bloqueado = NULL;

    io->libre = true;



    sem_post(&sem_procesos_ready);

}



t_io_kernel *io_libre(tipo_io_KS tipo)

{

    pthread_mutex_lock(&mutex_IOs);



    for (int i = 0; i < list_size(ios_conectadas); i++)

    {

        t_io_kernel *io = list_get(ios_conectadas, i);



        if (io->tipo == tipo && io->libre)

        {

            io->libre = false;

            pthread_mutex_unlock(&mutex_IOs);

            return io;

        }

    }



    pthread_mutex_unlock(&mutex_IOs);

    return NULL;

}

// ## EXEC → BLOCK

void bloqueado_io(t_cpu *cpu)

{

    t_pcb *pcb = cpu->pcb_ejecutando;



    if (pcb == NULL)

    {

        log_error(logger, "CPU %d pidió IO pero no tenía PCB ejecutando", cpu->id_cpu);

        return;

    }



    cambiar_estado(pcb, BLOCK);



    pthread_mutex_lock(&mutex_block);

    queue_push(cola_block, pcb);

    pthread_mutex_unlock(&mutex_block);



    liberar_cpu(cpu);

}



void manejar_sleep(t_cpu *cpu)

{

    t_pcb *pcb = cpu->pcb_ejecutando;



    if (pcb == NULL)

    {

        log_error(logger, "CPU %d pidió SLEEP pero no tenía PCB ejecutando", cpu->id_cpu);

        return;

    }



    t_list *valores = recibir_paquete(cpu->socket_dispatch);



    if (list_size(valores) < 1)

    {

        log_error(logger, "SLEEP inválido: faltan parámetros");

        list_destroy_and_destroy_elements(valores, free);

        return;

    }



    int tiempo = *((int *)list_get(valores, 1));



    log_info(logger, "## (%d) - Solicitó syscall: SLEEP", pcb->pid);



    t_io_kernel *io = io_libre(IO_SLEEP);



    if (io == NULL)

    {

        log_error(logger, "No hay IO SLEEP disponible");

        list_destroy_and_destroy_elements(valores, free);

        return;

    }



    bloqueado_io(cpu);



    io->pcb_bloqueado = pcb;



    t_paquete *paquete = crear_paquete(OP_KS_IO_SLEEP, crear_buffer());



    agregar_a_paquete(paquete, &tiempo, sizeof(int));

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));



    enviar_paquete(paquete, io->socket);



    destruir_paquete(paquete);

    list_destroy_and_destroy_elements(valores, free);

}



void manejar_stdin(t_cpu *cpu)

{

    t_pcb *pcb = cpu->pcb_ejecutando;



    if (pcb == NULL)

    {

        log_error(logger, "CPU %d pidió STDIN pero no tenía PCB ejecutando", cpu->id_cpu);

        return;

    }



    t_list *valores = recibir_paquete(cpu->socket_dispatch);



    if (list_size(valores) < 2)

    {

        log_error(logger, "STDIN inválido: faltan parámetros");

        list_destroy_and_destroy_elements(valores, free);

        return;

    }



    // int direccion_logica = *((int*) list_get(valores, 0));

    int tamanio = *((int *)list_get(valores, 1));



    log_info(logger, "## (%d) - Solicitó syscall: STDIN", pcb->pid);



    t_io_kernel *io = io_libre(IO_STDIN);



    if (io == NULL)

    {

        log_error(logger, "No hay IO STDIN disponible");

        list_destroy_and_destroy_elements(valores, free);

        return;

    }



    bloqueado_io(cpu);



    io->pcb_bloqueado = pcb;



    t_paquete *paquete = crear_paquete(OP_KS_IO_STDIN, crear_buffer());



    agregar_a_paquete(paquete, &tamanio, sizeof(int));

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));



    enviar_paquete(paquete, io->socket);



    destruir_paquete(paquete);

    list_destroy_and_destroy_elements(valores, free);

}



void manejar_stdout(t_cpu *cpu)

{

    t_pcb *pcb = cpu->pcb_ejecutando;



    if (pcb == NULL)

    {

        log_error(logger, "CPU %d pidió STDOUT pero no tenía PCB ejecutando", cpu->id_cpu);

        return;

    }



    t_list *valores = recibir_paquete(cpu->socket_dispatch);



    if (list_size(valores) < 2)

    {

        log_error(logger, "STDOUT inválido: faltan parámetros");

        list_destroy_and_destroy_elements(valores, free);

        return;

    }



    int direccion_logica = *((int *)list_get(valores, 0));

    int tamanio = *((int *)list_get(valores, 1));



    log_info(logger, "## (%d) - Solicitó syscall: STDOUT", pcb->pid);



    t_io_kernel *io = io_libre(IO_STDOUT);



    if (io == NULL)

    {

        log_error(logger, "No hay IO STDOUT disponible");

        list_destroy_and_destroy_elements(valores, free);

        return;

    }



    bloqueado_io(cpu);



    io->pcb_bloqueado = pcb;



    // Memory todavia no esta del todo hecha, desp se reemplaza por OP_KS_KM_READ.

    // lo hacemos mockeado



    char *contenido_mock = "STDOUT MOCK";

    int size = strlen(contenido_mock);



    t_paquete *paquete = crear_paquete(OP_KS_IO_STDOUT, crear_buffer());



    agregar_a_paquete(paquete, contenido_mock, size);

    agregar_a_paquete(paquete, &size, sizeof(int));

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));



    enviar_paquete(paquete, io->socket);



    destruir_paquete(paquete);

    list_destroy_and_destroy_elements(valores, free);



    // Más adelante direccion_logica y tamanio se usan para pedirle a Memory.



    (void)direccion_logica;

    (void)tamanio;

}


