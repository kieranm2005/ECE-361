CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra
LDLIBS  = -lm
TARGET  = serverroom

OBJS    = main.o \
          sensor.o fsm.o store.o aux.o report.o \
          bits.o \
          iom361_r4.o

TEST_BIN  = tests/test_project
TEST_OBJS = tests/test_project.o

.PHONY: all test regress clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDLIBS)

main.o: main.c iom361_r4.h sensor.h fsm.h store.h aux.h report.h
	$(CC) $(CFLAGS) -c -o $@ main.c

sensor.o: sensor.c sensor.h iom361_r4.h
	$(CC) $(CFLAGS) -c -o $@ sensor.c

fsm.o: fsm.c fsm.h sensor.h bits.h iom361_r4.h
	$(CC) $(CFLAGS) -c -o $@ fsm.c

store.o: store.c store.h sensor.h
	$(CC) $(CFLAGS) -c -o $@ store.c

aux.o: aux.c aux.h sensor.h
	$(CC) $(CFLAGS) -c -o $@ aux.c

report.o: report.c report.h store.h sensor.h
	$(CC) $(CFLAGS) -c -o $@ report.c

bits.o: bits.c bits.h
	$(CC) $(CFLAGS) -c -o $@ bits.c

iom361_r4.o: iom361_r4.c iom361_r4.h
	$(CC) $(CFLAGS) -c -o $@ iom361_r4.c

$(TEST_BIN): $(TEST_OBJS) $(filter-out main.o,$(OBJS))
	$(CC) $(CFLAGS) -o $@ $(TEST_OBJS) $(filter-out main.o,$(OBJS)) $(LDLIBS)

tests/test_project.o: tests/test_project.c iom361_r4.h sensor.h store.h aux.h report.h fsm.h bits.h
	$(CC) $(CFLAGS) -I. -c -o $@ tests/test_project.c

test: $(TARGET) $(TEST_BIN)
	./$(TEST_BIN)
	sh scenarios/regress.sh

regress: $(TARGET)
	sh scenarios/regress.sh

clean:
	rm -f $(TARGET) $(OBJS) $(TEST_BIN) $(TEST_OBJS)