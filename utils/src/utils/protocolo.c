#include "protocolo.h"
#include "utils.h"

// ------------------------------------------------------------------------------------------
// -- Recibir --
// ------------------------------------------------------------------------------------------

//GENERICAS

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

void destruir_buffer_pro(t_buffer* buffer){
	if(buffer->stream != NULL){
		free(buffer->stream);
	}
	free(buffer);
}


// recibo datos del socket

t_buffer* recibir_todo_el_buffer_pro(int conexion){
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


t_buffer* crear_buffer_pro(){
	t_buffer* buffer = malloc(sizeof(t_buffer));
	buffer->size = 0;
	buffer->stream = NULL;
	return buffer;
}


t_paquete* crear_paquete_pro(op_code cod_op, t_buffer* un_buffer){
	t_paquete* un_paquete = malloc(sizeof(t_paquete));
	un_paquete->codigo_operacion = cod_op;
	un_paquete->buffer=un_buffer;
	return un_paquete;
	
}

void destruir_paquete_pro(t_paquete* paquete){
	destruir_buffer_pro(paquete->buffer);
	free(paquete);
}

// convierte en bytes para enviarlo por socket 

void* serializar_paquete_pro(t_paquete* paquete){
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


//  envio de datos entre modulos 

void enviar_paquete_pro(t_paquete* paquete, int conexion){
	void* stream_a_enviar = serializar_paquete_pro(paquete);
	int bytes = paquete->buffer->size + 2* sizeof(int);
	send(conexion, stream_a_enviar, bytes, 0);
	free(stream_a_enviar);
}

