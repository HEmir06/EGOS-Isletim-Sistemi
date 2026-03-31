KERNEL := kernel.elf
CC := gcc
LD := ld

CFLAGS := -m32 -Wall -Wextra -O2 -ffreestanding -fno-pie -fno-stack-protector -mgeneral-regs-only
LDFLAGS := -m elf_i386 -T linker.ld -nostdlib -z max-page-size=0x1000

CFILES := $(shell find src -type f -name '*.c')
SFILES := $(shell find src -type f -name '*.S')
OBJ := $(CFILES:.c=.o) $(SFILES:.S=.o)

.PHONY: all iso clean

all: $(KERNEL)

$(KERNEL): $(OBJ)
	$(LD) $(LDFLAGS) $(OBJ) -o $@

%.o: %.c
	$(CC) $(CFLAGS) -Isrc -c $< -o $@

%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@

EGOS.iso: $(KERNEL)
	mkdir -p isodir/boot/grub
	cp $(KERNEL) isodir/boot/
	cp grub.cfg isodir/boot/grub/grub.cfg
	grub-mkrescue -o EGOS.iso isodir

iso: EGOS.iso

clean:
	rm -f $(OBJ) $(KERNEL) EGOS.iso
	rm -rf isodir
