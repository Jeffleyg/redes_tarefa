#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "roteador.h"

// Função para carregar as informações de TODOS os roteadores (IP e porta)
// Isso será útil para a thread sender saber para onde enviar as mensagens.
void load_routers_config(RouterState* state) {
    FILE *file = fopen("roteador.config", "r");
    if (file == NULL) {
        perror("Erro ao abrir roteador.config");
        exit(EXIT_FAILURE);
    }

    int id, port;
    char ip[IP_ADDR_LEN];
    int count = 0;
    while (fscanf(file, "%d %d %s", &id, &port, ip) != EOF && count < MAX_ROUTERS) {
        state->all_routers[count].id = id;
        state->all_routers[count].port = port;
        strcpy(state->all_routers[count].ip, ip);
        
        // Se este é o roteador atual, armazena suas próprias informações
        if (id == state->id) {
            state->port = port;
            strcpy(state->ip_address, ip);
        }
        count++;
    }
    state->total_routers = count;

    if (state->port == 0) {
        fprintf(stderr, "Erro: Roteador com ID %d não encontrado em roteador.config\n", state->id);
        fclose(file);
        exit(EXIT_FAILURE);
    }
    
    printf("Configuracao do roteador %d: Porta %d, IP %s\n", state->id, state->port, state->ip_address);
    fclose(file);
}

// Função para carregar os enlaces do roteador atual
void load_links_config(RouterState* state, int router_id) {
    FILE *file = fopen("enlaces.config", "r");
    if (file == NULL) {
        perror("Erro ao abrir enlaces.config");
        exit(EXIT_FAILURE);
    }

    int id1, id2, custo;
    state->neighbor_count = 0;
    while (fscanf(file, "%d %d %d", &id1, &id2, &custo) != EOF) {
        if (id1 == router_id) {
            state->neighbors[state->neighbor_count].id = id2;
            state->neighbors[state->neighbor_count].custo = custo;
            state->neighbor_count++;
        } else if (id2 == router_id) { // Enlaces são simétricos 
            state->neighbors[state->neighbor_count].id = id1;
            state->neighbors[state->neighbor_count].custo = custo;
            state->neighbor_count++;
        }
    }

    printf("Roteador %d tem %d vizinhos:\n", router_id, state->neighbor_count);
    for (int i = 0; i < state->neighbor_count; i++) {
        printf("- V %d, C %d\n", state->neighbors[i].id, state->neighbors[i].custo);
    }
    fclose(file);
}