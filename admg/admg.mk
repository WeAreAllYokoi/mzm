# The ADMG-101 build: `make admg` writes mzm_us.admgrom, which runs on ADMG-101 only
#
# It's the game built from the same source, with admg/sram_misc.c in place of src/sram_misc.c, linked by the ADMG parts
# of linker.ld, and with the ADMG parts of src/menus/file_select.c. The retail build doesn't use any of this, and still
# builds the retail ROM exactly

ifneq (,$(filter admg,$(MAKECMDGOALS)))
ifneq ($(REGION)$(filter-out 0,$(DEBUG)),us)
$(error The ADMG-101 build is of the USA version without DEBUG)
endif
endif

ADMG_ROM := mzm_us.admgrom
ADMG_ELF := mzm_us_admg.elf
ADMG_CARTRIDGE := mzm_us_admg.gba
ADMG_LD_SCRIPT := linker_admg.ld.pp
ADMG_META := admg-meta.txt
ADMG_OBJ := $(patsubst %.c,%.o,$(wildcard admg/*.c)) admg/file_select.o \
	$(filter-out src/sram_misc.o src/menus/file_select.o,$(OBJ))

# A file both builds compile, each in its own way, so each has an object of its own
admg/file_select.s: src/menus/file_select.c
	$(MSG) CC $@
	$Q$(PREPROC) $< $(PREPROCFLAGS) | $(CPP) $(CPPFLAGS) -DADMG | $(CC) -o $@ $(CFLAGS) && printf '\t.align 2, 0 @ dont insert nops\n' >> $@

ADMGSYM := $(TOOLS_DIR)/admgsym/admgsym
ADMGEXT := $(TOOLS_DIR)/admgext/admgext

# A step that fails leaves nothing behind that the next make would take for finished
.DELETE_ON_ERROR:

# The save's regions and structs are in headers, which the other rules don't follow
$(patsubst %.c,%.s,$(wildcard admg/*.c)) admg/file_select.s: $(wildcard include/admg_*.h) include/structs/save_file.h

.PHONY: admg
admg: $(ADMG_ROM)

# The cartridge, then the extended ROM's data, then the symbol table with the hack's title, version and ID
$(ADMG_ROM): $(ADMG_ELF) $(GBAFIX) $(ADMGSYM) $(ADMGEXT) $(ADMG_META)
	$(MSG) ADMGROM $@
	$Q$(OBJCOPY) -O binary --gap-fill 0xff -R .romx $< $(ADMG_CARTRIDGE)
	$Q$(GBAFIX) $(ADMG_CARTRIDGE) -t$(GAME_TITLE) -c$(GAME_CODE) -m$(MAKER_CODE) -r$(GAME_REVISION)
	$Q$(ADMGEXT) $< $(ADMG_CARTRIDGE) $@
	$Q$(ADMGSYM) embed --meta $(ADMG_META) $< $@

$(ADMG_ELF): $(ADMG_OBJ) $(ADMG_LD_SCRIPT)
	$(MSG) LD $@
	$Q$(LD) $(LDFLAGS) -n -T $(ADMG_LD_SCRIPT) -Map=$(ADMG_ELF:.elf=.map) $(LIBS) -o $@

$(ADMG_LD_SCRIPT): linker.ld
	$(MSG) CPP $@
	$Q$(CPP) $(CPPFLAGS) -DADMG $< -o $@

$(ADMGSYM) $(ADMGEXT): %: %.c
	$(MAKE) -C $(@D)

.PHONY: admg-clean
clean: admg-clean
admg-clean:
	$(MSG) RM the ADMG-101 build
	$Q$(RM) admg/*.o admg/*.s $(ADMG_ROM) $(ADMG_ELF) $(ADMG_ELF:.elf=.map) $(ADMG_CARTRIDGE) $(ADMG_LD_SCRIPT)
	$Q$(MAKE) -C $(TOOLS_DIR)/admgsym clean
	$Q$(MAKE) -C $(TOOLS_DIR)/admgext clean
