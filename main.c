#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <time.h>
#include "roteador.h"

// --- Funções para Fila de ENTRADA ---
void init_entrada_queue(entradaMessageQueue *q) {
    q->head = q->tail = NULL;
    pthread_mutex_init(&q->lock, NULL);
}

void enqueue_entrada(entradaMessageQueue *q, Message msg) {
    entradaMessageNode *newNode = (entradaMessageNode*)malloc(sizeof(entradaMessageNode));
    newNode->msg = msg;
    newNode->next = NULL;

    pthread_mutex_lock(&q->lock);
    if (q->tail == NULL) {
        q->head = q->tail = newNode;
    } else {
        q->tail->next = newNode;
        q->tail = newNode;
    }
    pthread_mutex_unlock(&q->lock);
}

int dequeue_entrada(entradaMessageQueue *q, Message *msg) {
    pthread_mutex_lock(&q->lock);
    if (q->head == NULL) {
        pthread_mutex_unlock(&q->lock);
        return 0; 
    }
    entradaMessageNode *temp = q->head;
    *msg = temp->msg;
    q->head = q->head->next;
    if (q->head == NULL) {
        q->tail = NULL;
    }
    free(temp);
    pthread_mutex_unlock(&q->lock);
    return 1;
}

// --- Funções para Fila de SAÍDA ---
void init_saida_queue(saidaMessageQueue *q) {
    q->head = q->tail = NULL;
    pthread_mutex_init(&q->lock, NULL);
}

void enqueue_saida(saidaMessageQueue *q, Message msg, int next_hop_id) {
    saidaMessageNode *newNode = (saidaMessageNode*)malloc(sizeof(saidaMessageNode));
    newNode->msg = msg;
    newNode->next_hop_id = next_hop_id;
    newNode->next = NULL;

    pthread_mutex_lock(&q->lock);
    if (q->tail == NULL) {
        q->head = q->tail = newNode;
    } else {
        q->tail->next = newNode;
        q->tail = newNode;
    }
    pthread_mutex_unlock(&q->lock);
}

int dequeue_saida(saidaMessageQueue *q, Message *msg, int *next_hop_id) {
    pthread_mutex_lock(&q->lock);
    if (q->head == NULL) {
        pthread_mutex_unlock(&q->lock);
        return 0;
    }
    saidaMessageNode *temp = q->head;
    *msg = temp->msg;
    *next_hop_id = temp->next_hop_id;
    q->head = q->head->next;
    if (q->head == NULL) {
        q->tail = NULL;
    }
    free(temp);
    pthread_mutex_unlock(&q->lock);
    return 1;
}


void print_routing_table(RouterState *state) {
    pthread_mutex_lock(&state->routing_lock);
    // Adiciona timestamp na impressão da tabela
    printf("\n--- Tabela de Roteamento do Roteador %d (Timestamp: %ld) ---\n", state->id, time(NULL));
    printf("| Destino | Proximo Salto | Custo |\n");
    printf("|---------|---------------|-------|\n");

    for (int i = 0; i < state->total_routers; i++) {
        int dest_id = state->all_routers[i].id;
        RoutingTableEntry entry = state->routing_table[dest_id];
        if (entry.custo == INFINITY) {
            printf("| %-7d | %-13s | INF   |\n", dest_id, "N/A");
        } else {
            printf("| %-7d | %-13d | %-5d |\n", dest_id, entry.next_hop_id, entry.custo);
        }
    }
    printf("---------------------------------------------------\n\n");
    pthread_mutex_unlock(&state->routing_lock);
}

void print_neighbor_dvs(RouterState *state) {
    pthread_mutex_lock(&state->routing_lock);
    printf("\n--- Vetores Distancia Recebidos (Roteador %d) ---\n", state->id);
    for(int i = 0; i < state->neighbor_count; i++) {
        int neighbor_id = state->neighbors[i].id;
        printf("  Vetor do Vizinho %d:\n    [", neighbor_id);
        for(int j=1; j <= state->total_routers; j++) {
             if(state->neighbor_dvs[neighbor_id][j] == INFINITY) {
                printf(" (Dt: %d, C: INF)", j);
            } else {
                printf(" (Dt: %d, C: %d)", j, state->neighbor_dvs[neighbor_id][j]);
            }
             if (j < state->total_routers) printf(",");
        }
        printf(" ]\n");
    }
    printf("---------------------------------------------------\n\n");
    pthread_mutex_unlock(&state->routing_lock);
}

// Envia o vetor distância atual para todos os vizinhos
void send_distance_vector(RouterState *state) {
    Message msg;
    msg.type = CONTROL;
    msg.source_id = state->id;

    pthread_mutex_lock(&state->routing_lock);
    memcpy(msg.payload.dv, state->my_dv, sizeof(DistanceVector));
    pthread_mutex_unlock(&state->routing_lock);

    printf("[%ld] Enviando vetor de distancia para vizinhos...\n", time(NULL));
    // (Opcional: imprimir vetor enviado)
    
    for (int i = 0; i < state->neighbor_count; i++) {
        int neighbor_id = state->neighbors[i].id;
        msg.destination_id = neighbor_id; 
        enqueue_saida(&state->saida_queue, msg, neighbor_id);
    }
}

// *** FUNÇÃO ATUALIZADA PARA ETAPA 03 ***
// Processa um vetor distância recebido (COM BELLMAN-FORD)
void process_distance_vector(RouterState *state, int from_neighbor_id, DistanceVector received_dv) {
    printf("[%ld] Vetor de distancia recebido de %d\n", time(NULL), from_neighbor_id);
    
    pthread_mutex_lock(&state->routing_lock);
    
    // 1. Armazena o vetor recebido do vizinho 
    memcpy(state->neighbor_dvs[from_neighbor_id], received_dv, sizeof(DistanceVector));
    
    // 2. Recalcula a tabela (Algoritmo Bellman-Ford Distribuído)
    int table_updated = 0;

    // Itera por todos os destinos possíveis
    for (int i = 0; i < state->total_routers; i++) {
        int dest_id = state->all_routers[i].id;

        // Custo para si mesmo é sempre 0
        if (dest_id == state->id) {
            continue;
        }

        int current_cost = state->routing_table[dest_id].custo;
        int min_cost = INFINITY;
        int best_next_hop = -1;

        // 2a. Verifica o custo do enlace direto (se for um vizinho)
        for (int j = 0; j < state->neighbor_count; j++) {
            if (state->neighbors[j].id == dest_id) {
                min_cost = state->neighbors[j].custo;
                best_next_hop = dest_id;
                break;
            }
        }

        // 2b. Verifica o custo via cada vizinho (Custo(eu, vizinho) + Custo(vizinho, destino))
        for (int j = 0; j < state->neighbor_count; j++) {
            int neighbor_id = state->neighbors[j].id;
            int cost_to_neighbor = state->neighbors[j].custo;
            int cost_from_neighbor_to_dest = state->neighbor_dvs[neighbor_id][dest_id];

            if (cost_from_neighbor_to_dest < INFINITY) {
                int total_cost = cost_to_neighbor + cost_from_neighbor_to_dest;
                if (total_cost > INFINITY) total_cost = INFINITY; // Evita overflow e contagem ao infinito

                if (total_cost < min_cost) {
                    min_cost = total_cost;
                    best_next_hop = neighbor_id;
                }
            }
        }

        // 3. Atualiza a tabela se um custo menor foi encontrado
        if (current_cost != min_cost) {
            state->routing_table[dest_id].custo = min_cost;
            state->routing_table[dest_id].next_hop_id = best_next_hop;
            state->my_dv[dest_id] = min_cost; // Atualiza o próprio vetor
            table_updated = 1;
        }
    }
    
    pthread_mutex_unlock(&state->routing_lock);

    // 4. Se a tabela mudou, imprime e envia atualização (Envio por Gatilho)
    if (table_updated) {
        printf("[%ld] Tabela de roteamento ATUALIZADA (gatilho).\n", time(NULL));
        print_routing_table(state);
        send_distance_vector(state); // Envio por gatilho
    }
}

// Inicializa a tabela de roteamento e o vetor distância local
void init_routing_table(RouterState *state) {
    pthread_mutex_lock(&state->routing_lock);
    
    // Inicializa tudo como infinito
    for (int i = 1; i <= MAX_ROUTERS; i++) {
        state->routing_table[i].custo = INFINITY;
        state->routing_table[i].next_hop_id = -1;
        state->my_dv[i] = INFINITY;
        for (int j = 1; j <= MAX_ROUTERS; j++) {
            state->neighbor_dvs[i][j] = INFINITY; 
        }
    }

    // Custo para si mesmo é 0
    state->routing_table[state->id].custo = 0;
    state->routing_table[state->id].next_hop_id = state->id;
    state->my_dv[state->id] = 0;

    // Custo para vizinhos diretos
    for (int i = 0; i < state->neighbor_count; i++) {
        int neighbor_id = state->neighbors[i].id;
        int custo = state->neighbors[i].custo;

        state->routing_table[neighbor_id].custo = custo;
        state->routing_table[neighbor_id].next_hop_id = neighbor_id;
        state->my_dv[neighbor_id] = custo;
    }

    pthread_mutex_unlock(&state->routing_lock);
    printf("Tabela de roteamento inicializada.\n");
    print_routing_table(state);
}


// Thread receiver: responsável por receber mensagens
void *receiver_thread(void *arg) {
    RouterState *state = (RouterState *)arg;
    struct sockaddr_in from_addr;
    socklen_t from_len = sizeof(from_addr);
    Message msg;

    while (1) {
        ssize_t bytes_received = recvfrom(state->udp_socket, &msg, sizeof(Message), 0,
                                          (struct sockaddr *)&from_addr, &from_len);
        if (bytes_received > 0) {
            if (msg.type == DATA) {
                 printf("[%ld] Mensagem de DADOS recebida de %d\n", time(NULL), msg.source_id);
            }
            
            enqueue_entrada(&state->entrada_queue, msg);
        }
    }
    return NULL;
}

// Thread sender: responsável por enviar mensagens
void *sender_thread(void *arg) {
    RouterState *state = (RouterState *)arg;
    Message msg;
    int next_hop_id;

    while (1) {
        if (dequeue_saida(&state->saida_queue, &msg, &next_hop_id)) {
            struct sockaddr_in dest_addr;
            RouterInfo dest_info = {0};

            for (int i = 0; i < state->total_routers; i++) {
                if (state->all_routers[i].id == next_hop_id) {
                    dest_info = state->all_routers[i];
                    break;
                }
            }

            if (dest_info.port != 0) {
                memset(&dest_addr, 0, sizeof(dest_addr));
                dest_addr.sin_family = AF_INET;
                dest_addr.sin_port = htons(dest_info.port);
                inet_pton(AF_INET, dest_info.ip, &dest_addr.sin_addr);

                sendto(state->udp_socket, &msg, sizeof(Message), 0,
                       (struct sockaddr *)&dest_addr, sizeof(dest_addr));
                
                if (msg.type == DATA) {
                     printf("[%ld] Mensagem (para %d) enviada para o proximo salto %d\n", time(NULL), msg.destination_id, next_hop_id);
                }
            } else {
                 printf("Erro: Proximo salto %d desconhecido.\n", next_hop_id);
            }
        }
        usleep(100000); 
    }
    return NULL;
}

// *** FUNÇÃO ATUALIZADA PARA ETAPA 03 ***
void *packet_handler_thread(void *arg) {
    RouterState *state = (RouterState *)arg;
    Message msg;
    
    while(1) {
        if (dequeue_entrada(&state->entrada_queue, &msg)) {
            
            if (msg.type == DATA) {
                // Mensagem de dados
                if (msg.destination_id == state->id) { 
                    // Mensagem para mim
                    printf("\n--- MENSAGEM RECEBIDA ---\n");
                    printf("De: Roteador %d\n", msg.source_id);
                    printf("Conteudo: %s\n", msg.payload.text);
                    printf("-------------------------\n\n");
                } else {
                    // Encaminhar a mensagem (Etapa 03)
                    pthread_mutex_lock(&state->routing_lock);
                    RoutingTableEntry entry = state->routing_table[msg.destination_id];
                    pthread_mutex_unlock(&state->routing_lock);

                    if (entry.custo < INFINITY && entry.next_hop_id != -1) {
                        // Imprime mensagem de encaminhamento
                        printf("[%ld] Roteador %d encaminhando mensagem de %d para o destino %d (proximo salto: %d)\n",
                               time(NULL), state->id, msg.source_id, msg.destination_id, entry.next_hop_id);
                        enqueue_saida(&state->saida_queue, msg, entry.next_hop_id);
                    } else {
                        printf("[%ld] Destino %d inacessivel, pacote de %d descartado.\n",
                               time(NULL), msg.destination_id, msg.source_id);
                    }
                }
            } 
            else if (msg.type == CONTROL) {
                // Mensagem de roteamento (Etapa 03)
                process_distance_vector(state, msg.source_id, msg.payload.dv);
            }
        }
        usleep(100000); 
    }
    return NULL;
}

// *** FUNÇÃO ATUALIZADA PARA ETAPA 03 ***
// Thread terminal: interface com o usuário
void *terminal_thread(void *arg) {
    RouterState *state = (RouterState *)arg;
    char buffer[256];
    int dest_id;
    char text_payload[PAYLOAD_SIZE];

    while (1) {
        printf("\n--- Menu do Roteador %d ---\n", state->id);
        printf("1. Enviar mensagem para um ROTEADOR\n"); // Atualizado
        printf("2. Exibir tabela de roteamento\n");
        printf("3. Exibir vetores distancia recebidos\n");
        printf("Digite sua escolha: ");
        
        if (fgets(buffer, sizeof(buffer), stdin) == NULL) continue;
        int choice = atoi(buffer);
        
        if (choice == 1) { // Funcionalidade da Etapa 03
            printf("Digite o ID do roteador de destino: ");
            if (fgets(buffer, sizeof(buffer), stdin) == NULL) continue;
            dest_id = atoi(buffer);

            if (dest_id == state->id) {
                printf("Erro: Nao e possivel enviar mensagem para si mesmo.\n");
                continue;
            }
            // Não verifica mais se é vizinho

            printf("Digite a mensagem (max %d caracteres): ", PAYLOAD_SIZE - 1);
            if (fgets(text_payload, sizeof(text_payload), stdin) == NULL) continue;
            text_payload[strcspn(text_payload, "\n")] = 0; 

            // Consulta a tabela de roteamento (Etapa 03)
            pthread_mutex_lock(&state->routing_lock);
            RoutingTableEntry entry = state->routing_table[dest_id];
            pthread_mutex_unlock(&state->routing_lock);

            if (entry.custo < INFINITY && entry.next_hop_id != -1) {
                Message msg;
                msg.type = DATA;
                msg.source_id = state->id;
                msg.destination_id = dest_id;
                strncpy(msg.payload.text, text_payload, PAYLOAD_SIZE);

                // Enfileira a mensagem com o próximo salto correto
                enqueue_saida(&state->saida_queue, msg, entry.next_hop_id);
                printf("Mensagem para %d enfileirada (proximo salto: %d).\n", dest_id, entry.next_hop_id);
            } else {
                printf("Erro: Destino %d inacessivel.\n", dest_id);
            }

        } else if (choice == 2) {
            print_routing_table(state);
        } else if (choice == 3) {
            print_neighbor_dvs(state);
        }
    }
    return NULL;
}

// Nova thread para envio periódico de vetor distância 
void *routing_thread(void *arg) {
    RouterState *state = (RouterState *)arg;
    
    sleep(5); 
    send_distance_vector(state);

    while(1) {
        sleep(ROUTING_INTERVAL_SECONDS);
        send_distance_vector(state);
    }
    return NULL;
}


int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s <ID do Roteador>\n", argv[0]);
        return 1;
    }

    RouterState state = {0};
    state.id = atoi(argv[1]);

    // 1. Carregar configurações
    load_routers_config(&state);
    load_links_config(&state, state.id);

    // 2. Inicializar filas
    init_entrada_queue(&state.entrada_queue);
    init_saida_queue(&state.saida_queue);

    // 3. Inicializar Tabela de Roteamento
    pthread_mutex_init(&state.routing_lock, NULL);
    init_routing_table(&state);

    // 4. Criar e inicializar o socket UDP
    state.udp_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (state.udp_socket < 0) {
        perror("Erro ao criar socket");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(state.port);
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(state.udp_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Erro de bind no socket");
        close(state.udp_socket);
        exit(EXIT_FAILURE);
    }
    printf("Socket UDP criado e vinculado na porta %d.\n", state.port);

    // 5. Criar as threads
    pthread_t threads[5];
    pthread_create(&threads[0], NULL, receiver_thread, &state);
    pthread_create(&threads[1], NULL, sender_thread, &state);
    pthread_create(&threads[2], NULL, packet_handler_thread, &state);
    pthread_create(&threads[3], NULL, terminal_thread, &state);
    pthread_create(&threads[4], NULL, routing_thread, &state);

    // 6. Aguardar as threads finalizarem
    for (int i = 0; i < 5; i++) {
        pthread_join(threads[i], NULL);
    }

    close(state.udp_socket);
    pthread_mutex_destroy(&state.entrada_queue.lock);
    pthread_mutex_destroy(&state.saida_queue.lock);
    pthread_mutex_destroy(&state.routing_lock);

    return 0;
}