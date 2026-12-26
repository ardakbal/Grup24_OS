# Sakarya Üniversitesi - Bilgisayar Mühendisliği Bölümü
# 2026-2027 Güz İşletim Sistemleri Dersi Projesi (Grup 24)
# Derleme dosyası (Makefile)

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2 -pthread -Isrc -Isrc/common
LDFLAGS = -pthread

TARGET  = sim
SRC_DIR = src
OBJ_DIR = build

SRCS    = $(SRC_DIR)/main.c \
          $(SRC_DIR)/producer.c \
          $(SRC_DIR)/consumer.c \
          $(SRC_DIR)/deadlock.c \
          $(SRC_DIR)/common/utils.c

OBJS    = $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR) $(TARGET)

run: all
	./$(TARGET) configs/deney1_dusuk_yuk.cfg
