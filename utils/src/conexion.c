
#include "conexion.h"

// ------------------------------------------------------------------------------------------
// -- Funciones de conexión TCP entre módulos --
// ------------------------------------------------------------------------------------------

// Crea y configura el socket de escucha del servidor en el puerto especificado.
// Retorna el descriptor del socket servidor o -1 en caso de error.
int iniciar_servidor(t_log *logger, const char *name, char *ip, char *puerto)
{
    struct addrinfo hints, *servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(NULL, puerto, &hints, &servinfo);

    // Creamos el socket de escucha del servidor.
    int socket_servidor =0;
    socket_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
    if(socket_servidor == -1){
        log_error(logger, "Error al crear el socket de escucha del servidor.\n");
        close(socket_servidor);
        return -1;
    }

    // Asociamos el socket a un puerto.
    bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);
        
    // Escuchamos las conexiones entrantes
    if(listen(socket_servidor, SOMAXCONN) == -1){
        log_error(logger, "Error a la hora de escuchar las conexiones con LISTEN.");
        close(socket_servidor);
        return -1;
    }

    log_info(logger, "Servidor listo! Esperando en modo escucha...\n");
    freeaddrinfo(servinfo); 
    return socket_servidor;
}

// Resuelve la dirección remota y establece una conexión TCP hacia el servidor.
// Devuelve el descriptor del socket cliente o -1 en caso de fallo.
int crear_conexion(char* ip, char* puerto, t_log* logger)
{
    struct addrinfo hints;
    struct addrinfo* server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    if (getaddrinfo(ip, puerto, &hints, &server_info) != 0) {
        log_error(logger, "Error al resolver la dirección y puerto.");
        return -1;
    }
    
    // Se crea el socket del cliente
    int socket_cliente = socket(server_info->ai_family,
                                server_info->ai_socktype,
                                server_info->ai_protocol);

    if (socket_cliente == -1) {
        log_error(logger, "Error al crear el socket.");
        freeaddrinfo(server_info);
        return -1;
    }
    
    // Conectamos el socket del cliente con el servidor (El servidor tiene que estar iniciado)
    if (connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) == -1) {
        log_error(logger, "Error al conectar el socket.");
        close(socket_cliente);
        freeaddrinfo(server_info);
        return -1;
    }

    freeaddrinfo(server_info);
    return socket_cliente;
}

// Acepta la siguiente conexión entrante en el socket servidor.
int esperar_cliente(int socket_servidor, t_log* logger){
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    return socket_cliente;
}

// Cierra el descriptor del socket cliente.
void liberar_conexion(int socket_cliente)
{
    close(socket_cliente);
    socket_cliente = -1;
}

// Cierra logger, configuración y la conexión principal antes de terminar el programa.
void terminar_programa(int conexion, t_log *logger, t_config *config)
{
    
    log_info(logger, "Se cerraran las conexiones, los archivos y finaliza el programa.\n");

    if (logger != NULL)
    {
        log_destroy(logger);
    }
    if (config != NULL)
    {
        config_destroy(config);
    }
    liberar_conexion(conexion);

}
//************************ VER*******************
// Envía un handshake al servidor con su tipo de módulo y espera la respuesta de confirmación.
/* int handshake_cliente(module_type modulo, int conexion, t_log* logger) {
    send(conexion, &modulo, sizeof(module_type), 0);
    uint32_t respuesta;
    recv(conexion, &respuesta, sizeof(uint32_t), 0);
    if(respuesta == 1) {
        log_info(logger, "Handshake exitoso con el servidor %s\n", get_nombre_modulo(modulo));
    } else {
        log_error(logger, "Error en el handshake con el servidor %s\n", get_nombre_modulo(modulo));
    }
    return respuesta;
}*/ 

int handshake_cliente(module_type modulo, int conexion, t_log* logger, char* nombre_servidor) {
    send(conexion, &modulo, sizeof(module_type), 0);

    uint32_t respuesta;
    recv(conexion, &respuesta, sizeof(uint32_t), 0);

    if(respuesta == 1) {
        log_info(logger, "Handshake exitoso con %s", nombre_servidor);
    } else {
        log_error(logger, "Error en el handshake con %s", nombre_servidor);
    }

    return respuesta;
}


// Recibe el handshake del cliente, valida conexion en base a la lista de permitidos, retorna el módulo si es válido o -1 si no lo es.
int handshake_servidor(int socket_cliente, t_log* logger, int* modulos_permitidos, int cantidad) {
    int modulo;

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
    uint32_t respuesta = permitido ? 1 : 0;
    send(socket_cliente, &respuesta, sizeof(uint32_t), 0);

    if (!permitido) {
        log_error(logger, "Conexión no permitida");
        close(socket_cliente);//quizas mas adelante no cerraria la conexion directamente
        return -1;
    }

    log_info(logger, "Se conectó módulo: %s", get_nombre_modulo(modulo));
    return modulo;
}

// Wrapper simple para conectar como cliente usando IP y puerto.
int levantar_conexion_como_cliente(char* ip, char* puerto, t_log* logger){

	int conexion = crear_conexion(ip, puerto, logger);
	return conexion;
}


// Función auxiliar para convertir el código de módulo a su nombre en string.
char* get_nombre_modulo(int modulo) {
    switch (modulo)
    {
    case MODULE_KERNEL_MEMORY:
        return "KERNEL_MEMORY";
    case MODULE_KERNEL_SCHEDULER:
        return "KERNEL_SCHEDULER";
    case MODULE_CPU:
        return "CPU";
    case MODULE_IO:
        return "IO";
    case MODULE_SWAP:
        return "SWAP";
    case MODULE_MEMORY_STICK:
        return "MEMORY_STICK";
    default:
        return NULL;
    }
}

