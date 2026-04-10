#include "utils.h"

int iniciar_servidor(char* puerto, t_log* un_log, char* msj_servidor){
    int socket_servidor;
    struct addrinfo hints, *servinfo;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC; 
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(NULL, puerto, &hints, &servinfo);
    socket_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);

    bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);
    listen(socket_servidor, SOMAXCONN);

    freeaddrinfo(servinfo);
    log_info(un_log, "SERVER: %s", msj_servidor);

    return socket_servidor;
}

int esperar_cliente(int socket_servidor, t_log* logger, char* msj) {
    log_info(logger,"Esperando Conexiones");
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    log_info(logger,"Alguien intenta conectarse");
    
    return socket_cliente;
}

int crear_conexion(char *ip, char* puerto) {
    struct addrinfo hints;
    struct addrinfo *server_info;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    //hints.ai_flags = AI_PASSIVE;

    getaddrinfo(ip, puerto, &hints, &server_info);
    int socket_cliente = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);

    // Evitar loop infinito: solo intenta una vez
    if(connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) == 0){
        freeaddrinfo(server_info);
        return socket_cliente;	
    } 
    freeaddrinfo(server_info);
    return -1;
}

void enviar_mensaje(char* mensaje, int socket_cliente) {
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = 1; //definir despues
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = strlen(mensaje) + 1;
    paquete->buffer->stream = malloc(paquete->buffer->size);
    memcpy(paquete->buffer->stream, mensaje, paquete->buffer->size);

    int bytes = paquete->buffer->size + 2 * sizeof(int);
    void* a_enviar = serializar_paquete(paquete, bytes);

    if (send(socket_cliente, &bytes, sizeof(int), 0) == -1) {
        perror("Error al enviar tamaño del paquete");
        free(a_enviar);
        eliminar_paquete(paquete);
        return;
    }

    if (send(socket_cliente, a_enviar, bytes, 0) == -1) {
        perror("Error al enviar mensaje");
    }

    free(a_enviar);
    eliminar_paquete(paquete);
}

void* recibir_mensaje(int socket_cliente, t_log* logger) {
    int size;
    char* buffer = recibir_buffer(&size, socket_cliente);
    if(buffer) log_info(logger, "Me llego el mensaje: %s", buffer);
    return buffer;
}

int recibir_cod_op(int socket_conexion){
    int cod_op;
    recv(socket_conexion,&cod_op,sizeof(int),MSG_WAITALL);
    printf("cod_op recibido\n");
    return cod_op;
}

int enviar_cod_op(int socket_conexion,int cod_op){ // usar cuando no es necesario mandar un paquete.
    int err=send(socket_conexion,&cod_op,sizeof(int),0);
    printf("cod_op enviado\n");
    return err;

};

t_paquete* crear_paquete(int cod_op) { 
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = cod_op;
    crear_buffer(paquete);
    return paquete;
}

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio) { // ejemplo : agregar_a_paquete(paquete, entero ,4) , se agrega la variable entero siendo este int cuyo valor en bytes son 4.
    paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio + sizeof(int));
    memcpy(paquete->buffer->stream + paquete->buffer->size, &tamanio, sizeof(int));
    memcpy(paquete->buffer->stream + paquete->buffer->size + sizeof(int), valor, tamanio);
    paquete->buffer->size += tamanio + sizeof(int);
}

void enviar_paquete(t_paquete* paquete, int socket_cliente) { // usar cuando es necesario mandar datos.
    int bytes = paquete->buffer->size + 2*sizeof(int);
    void* a_enviar = serializar_paquete(paquete, bytes);
    send(socket_cliente, a_enviar, bytes, 0);
    free(a_enviar);
}

void* serializar_paquete(t_paquete* paquete, int bytes) {
    void * magic = malloc(bytes);
    int desplazamiento = 0;
    memcpy(magic + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
    desplazamiento+= sizeof(int);
    memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(int));
    desplazamiento+= sizeof(int);
    memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
    desplazamiento+= paquete->buffer->size;
    return magic;
}  

void eliminar_paquete(t_paquete* paquete) {
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
}

void crear_buffer(t_paquete* paquete) {
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = 0;
    paquete->buffer->stream = NULL;
}

void liberar_conexion(int socket_cliente) {
    close(socket_cliente);
}

void* recibir_buffer(int* size, int socket_cliente) {

    int bytes_recibidos = recv(socket_cliente, size, sizeof(int), 0);
    if (bytes_recibidos <= 0) {
        return NULL; 
    }
    void* buffer = malloc(*size);
    if (!buffer) return NULL;
    int total_recibido = 0;
    while (total_recibido < *size) {
        bytes_recibidos = recv(socket_cliente, buffer + total_recibido, *size - total_recibido, 0);
        if (bytes_recibidos <= 0) {
            free(buffer);
            return NULL;
        }
        total_recibido += bytes_recibidos;
    }
    return buffer;

}

t_list* recibir_paquete(int socket_cliente) { //usar antes recibir_cod_operacion , para saber como deserializar el apquete.
    
    t_list* valores = list_create();
    int size;
    void* buffer = recibir_buffer(&size, socket_cliente);
    if (!buffer || size <= 0) {
        return valores;
    }
    int desplazamiento = 0;
    while (desplazamiento < size) {
        int tamanio;
        memcpy(&tamanio, buffer + desplazamiento, sizeof(int));
        desplazamiento += sizeof(int);
        char* valor = malloc(tamanio);
        memcpy(valor, buffer + desplazamiento, tamanio);
        desplazamiento += tamanio;
        list_add(valores, valor);
    }
    free(buffer);
    return valores;
}





