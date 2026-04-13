#include "protocolo.h"
#include "conexion.h"

// ------------------------------------------------------------------------------------------
// -- Funciones de protocolo de comunicación --
// ------------------------------------------------------------------------------------------

// Lee el código de operación enviado por el cliente/servidor.
// Si la lectura falla, cierra la conexión y retorna -1.
int recibir_operacion(int socket_cliente)
{
	int cod_op;
	if(recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) > 0)
		return cod_op;
	else
	{
		liberar_conexion(socket_cliente);
		return -1;
	}
}

// Libera la memoria de un buffer y su contenido.
void destruir_buffer(t_buffer* buffer){
	if(buffer->stream != NULL){
		free(buffer->stream);
	}
	free(buffer);
}


// Recibe un buffer completo desde el socket: primero su tamaño y luego su contenido.
t_buffer* recibir_buffer(int conexion){
	t_buffer* buffer = malloc(sizeof(t_buffer));

	if(recv(conexion, &(buffer->size), sizeof(int), MSG_WAITALL) > 0){
		buffer->stream = malloc(buffer->size);
		if(recv(conexion, buffer->stream, buffer->size, MSG_WAITALL) > 0){
			return buffer;
		}else{
			printf("Error al recibir el buffer de la conexion\n");
			exit(EXIT_FAILURE);
		}
	}else{
		printf("Error al recibir el tamaño del buffer de la conexion");
        exit(EXIT_FAILURE);
	}

	return buffer;
}

// Crea un buffer vacío listo para ser llenado.
t_buffer* crear_buffer(){
	t_buffer* buffer = malloc(sizeof(t_buffer));
	buffer->size = 0;
	buffer->stream = NULL;
	return buffer;
}


// Crea un paquete con el código de operación y su buffer asociado.
t_paquete* crear_paquete(op_code cod_op, t_buffer* un_buffer){
	t_paquete* un_paquete = malloc(sizeof(t_paquete));
	un_paquete->codigo_operacion = cod_op;
	un_paquete->buffer = un_buffer;
	return un_paquete;
}

// Libera la memoria del paquete y del buffer que contiene.
void destruir_paquete(t_paquete* paquete){
	destruir_buffer(paquete->buffer);
	free(paquete);
}

// Serializa el paquete en un bloque contiguo de memoria listo para enviar.
void* serializar_paquete(t_paquete* paquete){
    int size_algo = paquete -> buffer -> size + 2*sizeof(int);
	void* algo = malloc(size_algo);
	int desplazamiento = 0;

	memcpy(algo + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
	desplazamiento += sizeof(int);
	memcpy(algo + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento += sizeof(int);
    memcpy(algo + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento += paquete->buffer->size;

	return algo;
}


// Envía el paquete serializado por el socket y libera el bloque temporal de envío.
void enviar_paquete(t_paquete* paquete, int conexion){
	void* stream_a_enviar = serializar_paquete(paquete);
	int bytes = paquete->buffer->size + 2* sizeof(int);
	send(conexion, stream_a_enviar, bytes, 0);
	free(stream_a_enviar);
}


// Valida conexion contra una lista de permitidos.
int handshake_servidor(int socket_cliente, t_log* logger, int* modulos_permitidos, int cantidad) {
    int modulo;
	char* nombres_modulos[] = {"KERNEL_MEMORY", "KERNEL_SCHEDULER", "CPU", "IO", "SWAP", "MEMORY_STICK"}; //Cambiar si se modifica el enum module_type

    // Recibir
    if (recv(socket_cliente, &modulo, sizeof(int), MSG_WAITALL) <= 0) {
        log_error(logger, "Error al recibir el módulo");
        close(socket_cliente);
        return -1;
    }

    // Validar contra lista
    bool permitido = false;
    for (int i = 0; i < cantidad; i++) {
        if (modulos_permitidos[i] == modulo) {
            permitido = true;
            break;
        }
    }
    // Responder
    uint32_t respuesta = permitido ? 0 : -1;
    send(socket_cliente, &respuesta, sizeof(uint32_t), 0);

    if (!permitido) {
        log_error(logger, "Conexión no permitida");
        close(socket_cliente);
        return -1;
    }

    log_info(logger, "Se conectó módulo: %s", nombres_modulos[modulo]);
    return modulo;
}