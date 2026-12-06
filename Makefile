CC                  := gcc
MINGW_CC            := x86_64-w64-mingw32-gcc
CFLAGS_COMMON       := -std=c17 -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion -I.
CFLAGS_DEBUG        := $(CFLAGS_COMMON) -g3 -O0 -DTARSKI_DEBUG
CFLAGS_ASAN         := $(CFLAGS_COMMON) -g3 -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -DTARSKI_DEBUG
CFLAGS_TEST_RELEASE := $(CFLAGS_COMMON) -O3
CFLAGS_RELEASE      := $(CFLAGS_COMMON) -O3 -DNDEBUG

BUILD_DIR      := build
CORE_SRCS      := core/arena.c core/intern.c core/sha256.c core/ed25519.c
NDJSON_SRCS    := decompiler/ndjson_stream.c
ENV_SRCS       := $(CORE_SRCS) decompiler/env_loader.c
DAG_SRCS       := $(ENV_SRCS) $(NDJSON_SRCS) decompiler/dag.c
ATTR_SRCS      := $(DAG_SRCS) decompiler/attribution.c
CONE_SRCS      := $(DAG_SRCS) decompiler/cone_slice.c
SIG_SRCS       := $(DAG_SRCS) decompiler/sig_extract.c
LADDER_SRCS    := $(SIG_SRCS) decompiler/ladder.c
EXPLAIN_SRCS   := decompiler/explain.c
GAUNTLET_SRCS  := core/sha256.c gauntlet/runner.c
REGISTRY_SRCS  := $(DAG_SRCS) registry/spec_registry.c
PREFLIGHT_SRCS := preflight/fuzzer.c
LEDGER_SRCS    := $(REGISTRY_SRCS) decompiler/attribution.c decompiler/sig_extract.c decompiler/ladder.c decompiler/explain.c gauntlet/runner.c ledger/receipt.c ledger/html_report.c ledger/badge.c
BATCH_SRCS     := $(LEDGER_SRCS) decompiler/cone_slice.c ledger/batch.c
SERVER_SRCS    := $(LEDGER_SRCS) server/http_server.c
ALL_SRCS       := $(SERVER_SRCS) decompiler/cone_slice.c ledger/batch.c $(PREFLIGHT_SRCS) main.c

.PHONY: all debug asan release launcher clean

all: release

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/web_assets.h: web/tarski-dag-gl.js web/tarski-viz.js scripts/gen_web_assets.py | $(BUILD_DIR)
	python3 scripts/gen_web_assets.py

debug: $(BUILD_DIR) $(BUILD_DIR)/web_assets.h
	$(CC) $(CFLAGS_DEBUG) $(CORE_SRCS) tests/test_core.c -o $(BUILD_DIR)/test_core
	$(CC) $(CFLAGS_DEBUG) $(NDJSON_SRCS) tests/test_ndjson.c -o $(BUILD_DIR)/test_ndjson
	$(CC) $(CFLAGS_DEBUG) $(SIG_SRCS) tests/test_env_loader.c -o $(BUILD_DIR)/test_env_loader
	$(CC) $(CFLAGS_DEBUG) $(CONE_SRCS) tests/test_cone_slice.c -o $(BUILD_DIR)/test_cone_slice
	$(CC) $(CFLAGS_DEBUG) $(DAG_SRCS) tests/test_dag.c -o $(BUILD_DIR)/test_dag
	$(CC) $(CFLAGS_DEBUG) $(ATTR_SRCS) tests/test_attribution.c -o $(BUILD_DIR)/test_attribution
	$(CC) $(CFLAGS_DEBUG) $(SIG_SRCS) tests/test_sig.c -o $(BUILD_DIR)/test_sig
	$(CC) $(CFLAGS_DEBUG) $(LADDER_SRCS) tests/test_ladder.c -o $(BUILD_DIR)/test_ladder
	$(CC) $(CFLAGS_DEBUG) $(EXPLAIN_SRCS) tests/test_explain.c -o $(BUILD_DIR)/test_explain
	$(CC) $(CFLAGS_DEBUG) $(GAUNTLET_SRCS) tests/test_gauntlet.c -o $(BUILD_DIR)/test_gauntlet
	$(CC) $(CFLAGS_DEBUG) $(REGISTRY_SRCS) tests/test_registry.c -o $(BUILD_DIR)/test_registry
	$(CC) $(CFLAGS_DEBUG) $(PREFLIGHT_SRCS) tests/test_preflight.c -o $(BUILD_DIR)/test_preflight
	$(CC) $(CFLAGS_DEBUG) $(LEDGER_SRCS) tests/test_ledger.c -o $(BUILD_DIR)/test_ledger
	$(CC) $(CFLAGS_DEBUG) $(SERVER_SRCS) tests/test_server.c -o $(BUILD_DIR)/test_server
	$(CC) $(CFLAGS_DEBUG) $(BATCH_SRCS) tests/test_batch.c -o $(BUILD_DIR)/test_batch
	$(CC) $(CFLAGS_DEBUG) $(ALL_SRCS) -o tarski
	./$(BUILD_DIR)/test_core
	./$(BUILD_DIR)/test_ndjson
	./$(BUILD_DIR)/test_env_loader
	./$(BUILD_DIR)/test_cone_slice
	./$(BUILD_DIR)/test_dag
	./$(BUILD_DIR)/test_attribution
	./$(BUILD_DIR)/test_sig
	./$(BUILD_DIR)/test_ladder
	./$(BUILD_DIR)/test_explain
	./$(BUILD_DIR)/test_gauntlet
	./$(BUILD_DIR)/test_registry
	./$(BUILD_DIR)/test_preflight
	./$(BUILD_DIR)/test_ledger
	./$(BUILD_DIR)/test_server
	./$(BUILD_DIR)/test_batch

asan: $(BUILD_DIR) $(BUILD_DIR)/web_assets.h
	$(CC) $(CFLAGS_ASAN) $(CORE_SRCS) tests/test_core.c -o $(BUILD_DIR)/test_core
	$(CC) $(CFLAGS_ASAN) $(NDJSON_SRCS) tests/test_ndjson.c -o $(BUILD_DIR)/test_ndjson
	$(CC) $(CFLAGS_ASAN) $(SIG_SRCS) tests/test_env_loader.c -o $(BUILD_DIR)/test_env_loader
	$(CC) $(CFLAGS_ASAN) $(CONE_SRCS) tests/test_cone_slice.c -o $(BUILD_DIR)/test_cone_slice
	$(CC) $(CFLAGS_ASAN) $(DAG_SRCS) tests/test_dag.c -o $(BUILD_DIR)/test_dag
	$(CC) $(CFLAGS_ASAN) $(ATTR_SRCS) tests/test_attribution.c -o $(BUILD_DIR)/test_attribution
	$(CC) $(CFLAGS_ASAN) $(SIG_SRCS) tests/test_sig.c -o $(BUILD_DIR)/test_sig
	$(CC) $(CFLAGS_ASAN) $(LADDER_SRCS) tests/test_ladder.c -o $(BUILD_DIR)/test_ladder
	$(CC) $(CFLAGS_ASAN) $(EXPLAIN_SRCS) tests/test_explain.c -o $(BUILD_DIR)/test_explain
	$(CC) $(CFLAGS_ASAN) $(GAUNTLET_SRCS) tests/test_gauntlet.c -o $(BUILD_DIR)/test_gauntlet
	$(CC) $(CFLAGS_ASAN) $(REGISTRY_SRCS) tests/test_registry.c -o $(BUILD_DIR)/test_registry
	$(CC) $(CFLAGS_ASAN) $(PREFLIGHT_SRCS) tests/test_preflight.c -o $(BUILD_DIR)/test_preflight
	$(CC) $(CFLAGS_ASAN) $(LEDGER_SRCS) tests/test_ledger.c -o $(BUILD_DIR)/test_ledger
	$(CC) $(CFLAGS_ASAN) $(SERVER_SRCS) tests/test_server.c -o $(BUILD_DIR)/test_server
	$(CC) $(CFLAGS_ASAN) $(BATCH_SRCS) tests/test_batch.c -o $(BUILD_DIR)/test_batch
	$(CC) $(CFLAGS_ASAN) $(ALL_SRCS) -o tarski
	./$(BUILD_DIR)/test_core
	./$(BUILD_DIR)/test_ndjson
	./$(BUILD_DIR)/test_env_loader
	./$(BUILD_DIR)/test_cone_slice
	./$(BUILD_DIR)/test_dag
	./$(BUILD_DIR)/test_attribution
	./$(BUILD_DIR)/test_sig
	./$(BUILD_DIR)/test_ladder
	./$(BUILD_DIR)/test_explain
	./$(BUILD_DIR)/test_gauntlet
	./$(BUILD_DIR)/test_registry
	./$(BUILD_DIR)/test_preflight
	./$(BUILD_DIR)/test_ledger
	./$(BUILD_DIR)/test_server
	./$(BUILD_DIR)/test_batch

release: $(BUILD_DIR) $(BUILD_DIR)/web_assets.h
	$(CC) $(CFLAGS_TEST_RELEASE) $(CORE_SRCS) tests/test_core.c -o $(BUILD_DIR)/test_core
	$(CC) $(CFLAGS_TEST_RELEASE) $(NDJSON_SRCS) tests/test_ndjson.c -o $(BUILD_DIR)/test_ndjson
	$(CC) $(CFLAGS_TEST_RELEASE) $(SIG_SRCS) tests/test_env_loader.c -o $(BUILD_DIR)/test_env_loader
	$(CC) $(CFLAGS_TEST_RELEASE) $(CONE_SRCS) tests/test_cone_slice.c -o $(BUILD_DIR)/test_cone_slice
	$(CC) $(CFLAGS_TEST_RELEASE) $(DAG_SRCS) tests/test_dag.c -o $(BUILD_DIR)/test_dag
	$(CC) $(CFLAGS_TEST_RELEASE) $(ATTR_SRCS) tests/test_attribution.c -o $(BUILD_DIR)/test_attribution
	$(CC) $(CFLAGS_TEST_RELEASE) $(SIG_SRCS) tests/test_sig.c -o $(BUILD_DIR)/test_sig
	$(CC) $(CFLAGS_TEST_RELEASE) $(LADDER_SRCS) tests/test_ladder.c -o $(BUILD_DIR)/test_ladder
	$(CC) $(CFLAGS_TEST_RELEASE) $(EXPLAIN_SRCS) tests/test_explain.c -o $(BUILD_DIR)/test_explain
	$(CC) $(CFLAGS_TEST_RELEASE) $(GAUNTLET_SRCS) tests/test_gauntlet.c -o $(BUILD_DIR)/test_gauntlet
	$(CC) $(CFLAGS_TEST_RELEASE) $(REGISTRY_SRCS) tests/test_registry.c -o $(BUILD_DIR)/test_registry
	$(CC) $(CFLAGS_TEST_RELEASE) $(PREFLIGHT_SRCS) tests/test_preflight.c -o $(BUILD_DIR)/test_preflight
	$(CC) $(CFLAGS_TEST_RELEASE) $(LEDGER_SRCS) tests/test_ledger.c -o $(BUILD_DIR)/test_ledger
	$(CC) $(CFLAGS_TEST_RELEASE) $(SERVER_SRCS) tests/test_server.c -o $(BUILD_DIR)/test_server
	$(CC) $(CFLAGS_TEST_RELEASE) $(BATCH_SRCS) tests/test_batch.c -o $(BUILD_DIR)/test_batch
	$(CC) $(CFLAGS_RELEASE) $(ALL_SRCS) -o tarski
	./$(BUILD_DIR)/test_core
	./$(BUILD_DIR)/test_ndjson
	./$(BUILD_DIR)/test_env_loader
	./$(BUILD_DIR)/test_cone_slice
	./$(BUILD_DIR)/test_dag
	./$(BUILD_DIR)/test_attribution
	./$(BUILD_DIR)/test_sig
	./$(BUILD_DIR)/test_ladder
	./$(BUILD_DIR)/test_explain
	./$(BUILD_DIR)/test_gauntlet
	./$(BUILD_DIR)/test_registry
	./$(BUILD_DIR)/test_preflight
	./$(BUILD_DIR)/test_ledger
	./$(BUILD_DIR)/test_server
	./$(BUILD_DIR)/test_batch

launcher:
	mkdir -p build
	x86_64-w64-mingw32-windres launcher/tarski.rc -O coff -o build/tarski_res.o
	$(MINGW_CC) -std=c17 -Wall -Wextra -Werror -O2 -mwindows -o tarski-studio.exe launcher/tarski_studio_win.c build/tarski_res.o -lws2_32 -lshell32
	@DESK=""; \
	for d in /mnt/c/Users/*/OneDrive/Desktop /mnt/c/Users/*/Desktop; do \
		if [ -d "$$d" ]; then DESK="$$d"; break; fi; \
	done; \
	if [ -n "$$DESK" ]; then \
		cp tarski-studio.exe "$$DESK/tarski-studio.exe"; \
		printf '@echo off\r\nstart "" "%%~dp0tarski-studio.exe" --report\r\n' > "$$DESK/Tarski Last Certificate.bat"; \
		echo "Installed tarski-studio.exe and 'Tarski Last Certificate.bat' -> $$DESK"; \
	else \
		echo "Built ./tarski-studio.exe (no Windows Desktop folder detected under /mnt/c/Users)"; \
	fi

clean:
	rm -rf $(BUILD_DIR) tarski tarski-studio.exe