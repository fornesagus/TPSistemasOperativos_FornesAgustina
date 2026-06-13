#include "protocolo.h"
#include "conexion.h"
// ------------------------------------------------------------------------------------------
// -- Funciones de protocolo de comunicación --
// ------------------------------------------------------------------------------------------

// Lee el código de operación enviado por el cliente/servidor.
// Si la lectura falla, cierra la conexión y retorna -1.
int recibir_cod_op(int socket_cliente)
{
	int cod_op;
	int bytes=recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL);
	if( bytes > 0)
		return cod_op;
	else
	{
		//liberar_conexion(socket_cliente);
		return bytes;
	}
	
}

int enviar_cod_op(int socket_cliente, int cod_op) {
	return send(socket_cliente, &cod_op, sizeof(int), 0);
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
/* t_paquete* recibir_paquete(int conexion){
	t_paquete* paquete = malloc(sizeof(t_paquete));

	if(recv(conexion, &(paquete->codigo_operacion), sizeof(int), MSG_WAITALL) <= 0){
		printf("Error al recibir el codigo de operacion\n");
		free(paquete);
		return NULL;
	}

	paquete->buffer = recibir_buffer(conexion);

	if(paquete->buffer == NULL){
		free(paquete);
		return NULL;
	}

	return paquete;
} */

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

// Agrega un valor al paquete, reservando el espacio necesario y actualizando el tamaño del buffer.
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio) {
    paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio + sizeof(int));
    memcpy(paquete->buffer->stream + paquete->buffer->size, &tamanio, sizeof(int));
    memcpy(paquete->buffer->stream + paquete->buffer->size + sizeof(int), valor, tamanio);
    paquete->buffer->size += tamanio + sizeof(int);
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
	//printf("Paquete enviado. Codigo de operacion: %d, tamaño del buffer: %d bytes\n", paquete->codigo_operacion, paquete->buffer->size);
}

t_list* recibir_paquete(int socket_cliente) {
    t_list* valores = list_create();
    t_buffer* buffer = recibir_buffer(socket_cliente);
    if (!buffer || buffer->size <= 0 || !buffer->stream) {
        if (buffer) destruir_buffer(buffer);
        return valores;
    }
    int desplazamiento = 0;
    while (desplazamiento < buffer->size) {
        int tamanio;
        memcpy(&tamanio, buffer->stream + desplazamiento, sizeof(int));
        desplazamiento += sizeof(int);
        char* valor = malloc(tamanio);
        memcpy(valor, buffer->stream + desplazamiento, tamanio);
        desplazamiento += tamanio;
        list_add(valores, valor);
    }
    destruir_buffer(buffer);
    return valores;
}



void* serializar_t_exec_context (t_exec_context* registros) {
    void* stream = malloc(7*sizeof(uint32_t)+4*sizeof(uint8_t)); //tamaño total del stream de registros
    memcpy(stream, &registros->PC, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t), &registros->AX, sizeof(uint8_t));
    memcpy(stream + sizeof(uint32_t) + sizeof(uint8_t), &registros->BX, sizeof(uint8_t));
    memcpy(stream + sizeof(uint32_t) + 2*sizeof(uint8_t), &registros->CX, sizeof(uint8_t));
    memcpy(stream + sizeof(uint32_t) + 3*sizeof(uint8_t), &registros->DX, sizeof(uint8_t));
    memcpy(stream + sizeof(uint32_t) + 4*sizeof(uint8_t), &registros->EAX, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*2 + 4*sizeof(uint8_t), &registros->EBX, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*3 + 4*sizeof(uint8_t), &registros->ECX, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*4 + 4*sizeof(uint8_t), &registros->EDX, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*5 + 4*sizeof(uint8_t), &registros->SI, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*6 + 4*sizeof(uint8_t), &registros->DI, sizeof(uint32_t));

    return stream;
}

t_exec_context* deserializar_t_exec_context (void* stream) {
    t_exec_context* registros = malloc(sizeof(t_exec_context));
    memcpy(&registros->PC, stream, sizeof(uint32_t));
    memcpy(&registros->AX, stream + sizeof(uint32_t), sizeof(uint8_t));
    memcpy(&registros->BX, stream + sizeof(uint32_t) + sizeof(uint8_t), sizeof(uint8_t));
    memcpy(&registros->CX, stream + sizeof(uint32_t) + 2*sizeof(uint8_t), sizeof(uint8_t));
    memcpy(&registros->DX, stream + sizeof(uint32_t) + 3*sizeof(uint8_t), sizeof(uint8_t));
    memcpy(&registros->EAX, stream + sizeof(uint32_t) + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->EBX, stream + sizeof(uint32_t)*2 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->ECX, stream + sizeof(uint32_t)*3 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->EDX, stream + sizeof(uint32_t)*4 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->SI, stream + sizeof(uint32_t)*5 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->DI, stream + sizeof(uint32_t)*6 + 4*sizeof(uint8_t), sizeof(uint32_t));

    return registros;

}


