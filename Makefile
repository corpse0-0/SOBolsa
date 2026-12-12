# Makefile do Trabalho 2 de SO - Bolsa de Valores
# (gerado com o Claude, Anthropic - ver declaracao de uso de IA)
 
# Compilador e Flags
CC      ?= gcc
CFLAGS  ?= -Wall -Wextra -O2 -g -pthread -I.
LDFLAGS ?= -pthread
 
# Ficheiros do programa
SRCS = BolsadeValores.c clearingHouse.c logger.c mercado.c supervisor.c trader.c
HDRS = types.h clearingHouse.h logger.h mercado.h supervisor.h trader.h
EXEC = bolsa
LOG  = testelog.txt
 
# Valgrind
VALGRIND       ?= valgrind
VALGRIND_FLAGS ?= --leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1
HELGRIND_FLAGS ?= --tool=helgrind --error-exitcode=1
 
# Configuracoes dos testes (passadas com -D; exigem #ifndef nos .h)
CONF_CARGA    = -DNUM_TRADERS=4 -DMIN_OPERACOES=100 -DMAX_OPERACOES=2000
CONF_DEADLOCK = -DNUM_TRADERS=2 -DMIN_OPERACOES=2000 -DMAX_OPERACOES=5000
CONF_PEQUENA  = -DNUM_TRADERS=4 -DMIN_OPERACOES=5 -DMAX_OPERACOES=10
 
# Numero de corridas do teste de deadlock
CORRIDAS = 30
 
.PHONY: all help run teste-normal teste-carga teste-deadlock testes valgrind helgrind clean
 
# Alvo por defeito: compila o programa com a configuracao normal
all: $(EXEC)
 
help:
	@echo "========================================================================"
	@echo " SO 2026/2027 - Trabalho 2: Bolsa de Valores"
	@echo "========================================================================"
	@echo "  make / make all     - Compila o programa (configuracao normal)"
	@echo "  make run            - Compila e corre o programa (log em $(LOG))"
	@echo "  make teste-normal   - Corre a configuracao normal e mostra os totais"
	@echo "  make teste-carga    - 4 traders com 100-2000 operacoes cada (alta concorrencia)"
	@echo "  make teste-deadlock - 2 traders com 2000-5000 operacoes, $(CORRIDAS) corridas"
	@echo "  make testes         - Corre os tres testes anteriores"
	@echo "  make valgrind       - Verifica erros e fugas de memoria (memcheck)"
	@echo "  make helgrind       - Procura race conditions entre threads (helgrind)"
	@echo "  make clean          - Remove executaveis e logs"
	@echo "========================================================================"
 
# --- Compilacao ---
 
$(EXEC): $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(SRCS) -o $@ $(LDFLAGS)
 
# --- Execucao ---
 
run: $(EXEC)
	rm -f $(LOG)
	./$(EXEC)
	@echo "Log escrito em $(LOG)"
 
# --- Testes ---
# Cada teste compila o seu proprio executavel, corre-o e guarda o log
# num ficheiro proprio. Os totais do inicio e do fim tem de ser iguais.
 
teste-normal: $(EXEC)
	rm -f $(LOG)
	./$(EXEC)
	mv $(LOG) log_normal.txt
	@echo "--- Teste normal: totais (inicio e fim) ---"
	@grep -E "Dinheiro total|Numero de" log_normal.txt
	@echo "Transacoes concluidas: $$(grep -c 'comprou' log_normal.txt)"
	@echo "Deadlocks detetados:   $$(grep -c 'DEADLOCK' log_normal.txt)"
 
teste-carga: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(CONF_CARGA) $(SRCS) -o bolsa_carga $(LDFLAGS)
	rm -f $(LOG)
	./bolsa_carga
	mv $(LOG) log_carga.txt
	@echo "--- Teste de carga: totais (inicio e fim) ---"
	@grep -E "Dinheiro total|Numero de" log_carga.txt
	@echo "Transacoes concluidas: $$(grep -c 'comprou' log_carga.txt)"
	@echo "Rollbacks:             $$(grep -c 'Rollback' log_carga.txt)"
	@echo "Deadlocks detetados:   $$(grep -c 'DEADLOCK' log_carga.txt)"
 
teste-deadlock: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(CONF_DEADLOCK) $(SRCS) -o bolsa_deadlock $(LDFLAGS)
	rm -f $(LOG) log_deadlock.txt
	@for i in $$(seq 1 $(CORRIDAS)); do \
		echo "Corrida $$i de $(CORRIDAS)"; \
		./bolsa_deadlock || exit 1; \
		echo "===== Corrida $$i =====" >> log_deadlock.txt; \
		cat $(LOG) >> log_deadlock.txt; \
		rm -f $(LOG); \
	done
	@echo "--- Teste de deadlock: deteccoes ---"
	@grep -E "DEADLOCK|abortada|Rollback da transacao do trader [0-9]+: Falha" log_deadlock.txt \
		|| echo "Nenhum deadlock nesta execucao (depende do escalonamento das threads)."
	@echo "--- Totais de cada corrida (inicio e fim) ---"
	@grep -E "=====|Dinheiro total" log_deadlock.txt
 
testes: teste-normal teste-carga teste-deadlock
 
# --- Valgrind ---
# Usam uma configuracao pequena, porque o valgrind torna o programa muito mais lento.
 
valgrind: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(CONF_PEQUENA) $(SRCS) -o bolsa_valgrind $(LDFLAGS)
	rm -f $(LOG)
	$(VALGRIND) $(VALGRIND_FLAGS) ./bolsa_valgrind
	rm -f $(LOG)
 
helgrind: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(CONF_PEQUENA) $(SRCS) -o bolsa_valgrind $(LDFLAGS)
	rm -f $(LOG)
	$(VALGRIND) $(HELGRIND_FLAGS) ./bolsa_valgrind
	rm -f $(LOG)
 
# --- Limpeza ---
 
clean:
	rm -f $(EXEC) bolsa_carga bolsa_deadlock bolsa_valgrind
	rm -f $(LOG) log_normal.txt log_carga.txt log_deadlock.txt
	@echo "Limpeza concluida."
 