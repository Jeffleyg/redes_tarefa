#ifndef ROTEADOR_H
#define ROTEADOR_H

#include <pthread.h>
#include <time.h>

#define MAX_NEIGHBORS 10
#define IP_ADDR_LEN 16
#define PAYLOAD_SIZE 100
#define MAX_ROUTERS 10 // Assumindo IDs de 1 a 10

// Valor "infinito" para o Bellman-Ford
#define INFINITY 9999
// Intervalo para envio periódico do vetor distância 
#define ROUTING_INTERVAL_SECONDS 10

// Enum para tipo de mensagem
typedef enum {
    CONTROL, // Mensagens de roteamento (Vetor Distância) [cite: 20]
    DATA     // Mensagens de dados (texto) [cite: 20]
} MessageType;

// Estrutura do Vetor Distância (índice = ID do roteador destino) [cite: 44]
// (Usamos MAX_ROUTERS + 1 para facilitar o acesso por ID, ex: dv[1], dv[2])
typedef int DistanceVector[MAX_ROUTERS + 1];

// Estrutura da mensagem trocada entre roteadores
typedef struct {
    MessageType type;       // Tipo: controle ou dado [cite: 22]
    int source_id;          // Endereço do roteador fonte [cite: 23]
    int destination_id;     // Endereço do roteador destino [cite: 23]
    
    // Payload pode ser um vetor distância (CONTROL) ou texto (DATA) [cite: 25, 26]
    union {
        char text[PAYLOAD_SIZE];
        DistanceVector dv;
    } payload;
} Message;

// --- Fila de Mensagens Recebidas (Entrada) --- [cite: 27]
typedef struct entradaMessageNode {
    Message msg;
    struct entradaMessageNode* next;
} entradaMessageNode;

typedef struct {
    entradaMessageNode *head, *tail;
    pthread_mutex_t lock;
} entradaMessageQueue;

// --- Fila de Mensagens a Enviar (Saída) --- [cite: 28]
// Para a Etapa 2, o next_hop_id será sempre o vizinho (Etapa 1)
// ou o destino de uma mensagem de controle
typedef struct saidaMessageNode {
    Message msg;
    int next_hop_id; // ID do vizinho para onde enviar
    struct saidaMessageNode* next;
} saidaMessageNode;

typedef struct {
    saidaMessageNode *head, *tail;
    pthread_mutex_t lock;
} saidaMessageQueue;


// Informações de um vizinho
typedef struct {
    int id;
    int custo;
} Neighbor;

// Informações de todos os roteadores (lido de roteador.config)
typedef struct {
    int id;
    int port;
    char ip[IP_ADDR_LEN];
} RouterInfo;

// Estrutura da Tabela de Roteamento [cite: 46]
typedef struct {
    int next_hop_id;
    int custo;
} RoutingTableEntry;

// Estrutura principal que guarda o estado do roteador
typedef struct {
    int id;
    char ip_address[IP_ADDR_LEN];
    int port;
    int udp_socket;
    
    Neighbor neighbors[MAX_NEIGHBORS];
    int neighbor_count;

    RouterInfo all_routers[MAX_ROUTERS];
    int total_routers;

    entradaMessageQueue entrada_queue; // Fila de entrada
    saidaMessageQueue saida_queue; // Fila de saída

    RoutingTableEntry routing_table[MAX_ROUTERS + 1];
    DistanceVector my_dv;
    DistanceVector neighbor_dvs[MAX_ROUTERS + 1];
    
    pthread_mutex_t routing_lock;

} RouterState;

// Declarações das funções de config.c
void load_routers_config(RouterState* state);
void load_links_config(RouterState* state, int router_id);

#endif // ROTEADOR_H