#include "conexion.h"
#include "protocolo.h"

int main(int argc, char* argv[]) {


    t_log* logger = log_create("swap.log", "SWAP", 1, LOG_LEVEL_INFO);

    t_config* config = config_create(argv[1]);
 
    char* PUERTO_KERNEL_MEMORY= config_get_string_value(config, "PUERTO_SWAP");
    char* IP_KERNEL_MEMORY= config_get_string_value(config, "IP_SWAP");
    int socket_conexion = crear_conexion(IP_KERNEL_MEMORY, PUERTO_KERNEL_MEMORY);
    
    

    log_info(logger, "Iniciando Swap");

    
    return 0;
}
