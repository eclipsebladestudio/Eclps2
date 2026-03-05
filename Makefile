MIPS_PREFIX	:= mips64r5900el-ps2-elf-
BINARY		:= binary.elf
GCC			:= $(MIPS_PREFIX)gcc
LD			:= $(MIPS_PREFIX)ld
ASSEMBLY	:= $(MIPS_PREFIX)as

BUILD		:= build
CK_BUILD	:= $(shell test -d $$PS2DEV))

PS2_INC		:= -I$(PS2SDK)/common/include -I$(PS2SDK)/ee/include
PS2_LIB		:= -L$(PS2SDK)/ee/lib -L$(PS2SDK)/ports/lib -ldebug -lkernel
PS2_LFILE	:= -T$(PS2SDK)/ee/startup/linkfile

INC			:= -Iinc/
SRC			:= src/
CODE		:= $(wildcard $(SRC)/*.c)
OBJS		:= $(patsubst %.c,build/%.o,$(CODE))

all: release

release: $(OBJS)
	$(GCC) $(PS2_LFILE) $(PS2_INC) $(PS2_LIB) $(FLAGS) -o $(BINARY) $?
	@echo Finished compilation...

clean:
	rm -rf $(BUILD) $(BINARY)

build/%.o: %.c
	$(GCC) $(INC) -c $^ -o $@

