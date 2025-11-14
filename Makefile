# Nome do compilador
CC = gcc

# Flags do compilador
# -g: adiciona informações de debug
# -Wall: ativa todos os warnings
# -pthread: linka com a biblioteca de pthreads
CFLAGS = -g -Wall -pthread

# Nome do executável
TARGET = roteador

# Lista de arquivos-fonte (.c)
SOURCES = main.c config.c

# Lista de arquivos-objeto (.o) gerados a partir dos fontes
OBJECTS = $(SOURCES:.c=.o)

# Regra principal: compila o programa
all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJECTS)

# Regra para compilar cada arquivo .c em .o
%.o: %.c roteador.h
	$(CC) $(CFLAGS) -c $< -o $@

# Regra para limpar os arquivos gerados
clean:
	rm -f $(TARGET) $(OBJECTS)# Nome do compilador
CC = gcc

# Flags do compilador
# -g: adiciona informações de debug
# -Wall: ativa todos os warnings
# -pthread: linka com a biblioteca de pthreads
CFLAGS = -g -Wall -pthread

# Nome do executável
TARGET = roteador

# Lista de arquivos-fonte (.c)
SOURCES = main.c config.c

# Lista de arquivos-objeto (.o) gerados a partir dos fontes
OBJECTS = $(SOURCES:.c=.o)

# Regra principal: compila o programa
all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJECTS)

# Regra para compilar cada arquivo .c em .o
%.o: %.c roteador.h
	$(CC) $(CFLAGS) -c $< -o $@

# Regra para limpar os arquivos gerados
clean:
	rm -f $(TARGET) $(OBJECTS)