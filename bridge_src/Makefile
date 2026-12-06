CC := x86_64-w64-mingw32-gcc
OBJDUMP := x86_64-w64-mingw32-objdump
CFLAGS := -O2 -fno-omit-frame-pointer -Wall -Wextra -Werror -D_WIN32_WINNT=0x0601
LDFLAGS := -shared -static-libgcc -Wl,--enable-stdcall-fixup
LIBS := -lkernel32 -luser32
OUT := ../NBA\ 2K22/dinput8.dll
OUTQ := ../NBA 2K22/dinput8.dll

SRCS := dinput8_proxy.c bridge_core.c

.PHONY: all clean verify

all: $(OUT)

$(OUT): $(SRCS) dinput8.def bridge_offsets.h bridge_ipc.h
	$(CC) $(CFLAGS) $(LDFLAGS) -o "$(OUTQ).tmp" $(SRCS) dinput8.def $(LIBS)
	mv -f "$(OUTQ).tmp" "$(OUTQ)"

verify: $(OUT)
	@echo "=== Export Table ==="
	$(OBJDUMP) -p "$(OUTQ)" | grep -A 25 "Export Address Table"
	@echo "=== Disassembly of Hook_GameMode_GetMode ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 55 "Hook_GameMode_GetMode"
	@echo "=== Disassembly of Hook_CartUpdateState ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 60 "Hook_CartUpdateState"
	@echo "=== Disassembly of Hook_ClearAllAnimOwned ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 35 "Hook_ClearAllAnimOwned"
	@echo "=== Disassembly of Hook_ResetUserInventoryVector ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 35 "Hook_ResetUserInventoryVector"
	@echo "=== Disassembly of Hook_GetArenaNetMode ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 45 "Hook_GetArenaNetMode"
	@echo "=== Disassembly of Hook_TkWorld_ActivateMenu ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 60 "Hook_TkWorld_ActivateMenu"
	@echo "=== Disassembly of Hook_PreludeLanding_GoToPractice ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 45 "Hook_PreludeLanding_GoToPractice"
	@echo "=== Disassembly of Hook_Story_GoToPractice ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 45 "Hook_Story_GoToPractice"
	@echo "=== Disassembly of Hook_WS_IsLoadFinished ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 45 "Hook_WS_IsLoadFinished"
	@echo "=== Disassembly of Hook_GetContentSeasonNumber ==="
	$(OBJDUMP) -d "$(OUTQ)" | grep -A 45 "Hook_GetContentSeasonNumber"

clean:
	rm -f "$(OUTQ)"
