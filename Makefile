# disable verbose builds by default
# If you want to see all the gory details of the build process,
# run "VERBOSE=yes make <target>"

ifndef VERBOSE
  	VERBOSE=no
endif
ifeq (,$(filter $(VERBOSE),Y yes))
  	Q=@
	v=
else
  	Q=
	v=v
endif

all:$(patsubst %,%/$(APP),$(TRGTDIRS))

#
# Configuration: tools/kconfig.mk provides the "make <name>_defconfig" /
# "make menuconfig" front ends (see configs/ for the ready-made ones), which
# write .config and regenerate obj/auto.conf and obj/autoconf.h from the
# Kconfig tree; obj/auto.conf sets ARCH_M68K/ARCH_ARM and the
# ONLY_68K/BUILD_*/COMPILE_ELF/STDIO_* options below. If .config doesn't
# exist -- no configuration has been chosen yet -- skip all of that and
# fall back to building every m68k multilib variant as a.out, matching this
# Makefile's behavior before the Kconfig migration, so a bare "make" still
# works with no defconfig step, same as it always has.
#
-include tools/kconfig.mk

ifneq ($(wildcard .config),)
-include obj/auto.conf
else
ONLY_68K=N
BUILD_CF=Y
BUILD_FAST=$(shell if $(CC) -mfastcall -E - < /dev/null >/dev/null 2>&1; then echo Y; else echo N; fi)
BUILD_SOFT_FLOAT=Y
BUILD_SHORT=Y
COMPILE_ELF=N
STDIO_WITH_LONG_LONG=N
STDIO_MAP_NEWLINE=Y
endif

ifneq (,$(filter $(ARCH_ARM),Y yes y))
	ARCHDIR=$(SRCDIR)/arch/arm
	CROSSPREFIX=arm-none-eabi-
	# The only ARM target so far is the Raspberry Pi port of pTOS, which
	# uses AAPCS hard-float with the base VFP unit; every RPI target's
	# FPU (vfp/neon-vfpv4/neon-fp-armv8) is call-ABI-compatible with
	# plain vfp.  There is no multilib fan-out for ARM (single build
	# variant, see MULTILIBDIRS below), so this is baked in rather than
	# left to callers to pass via ARCH_CFLAGS -- "make ptos_arm_defconfig
	# && make" should produce a usable library on its own.
	ARM_ABI_CFLAGS=-mfloat-abi=hard -mfpu=vfp
else ifneq (,$(filter $(ARCH_X86_64),Y yes y))
	ARCHDIR=$(SRCDIR)/arch/x86_64
	# x86-64 ILP32 userspace ABI: kernel is LP64, userspace is ILP32
	# (32-bit int/long/pointer, 64-bit long long). Use the native x86_64
	# toolchain with ILP32 ABI flags.
	CROSSPREFIX=x86_64-linux-gnux32-
	# ILP32 ABI: -mx32 selects the x32 psABI (ELFCLASS32 program headers,
	# but genuine EM_X86_64 long-mode code). This is the userspace ABI
	# pTOS expects (see pTOS issue #329).
	ARM_ABI_CFLAGS=-mx32
else
	ARCHDIR=$(SRCDIR)/arch/m68k
	ifneq (,$(filter $(COMPILE_ELF),Y yes y))
		CROSSPREFIX=m68k-atari-mintelf-
	else
	  	CROSSPREFIX=m68k-atari-mint-
	endif
	ARM_ABI_CFLAGS=
endif

CFLAGS=\
	   -Wall -Wstrict-prototypes -Wmissing-prototypes -Wdeclaration-after-statement -Werror \
	   $(ARM_ABI_CFLAGS) \
	   $(ARCH_CFLAGS) \
	   -Os \
	   -fomit-frame-pointer

-include Make.config
-include Make.config.local

CC=$(CROSSPREFIX)gcc
LD=$(CROSSPREFIX)ld
CPP=$(CROSSPREFIX)cpp
OBJCOPY=$(CROSSPREFIX)objcopy
AR=$(CROSSPREFIX)ar
RANLIB=$(CROSSPREFIX)ranlib

INCLUDE=-Iinclude -I$(SRCDIR) -Iobj

ifneq (,$(filter $(STDIO_WITH_LONG_LONG),Y yes y))
	CFLAGS+=-DSTDIO_WITH_LONG_LONG
endif

ifneq (,$(filter $(STDIO_MAP_NEWLINE),Y yes y))
	CFLAGS+=-DSTDIO_MAP_NEWLINE
endif

STARTUP= \
	$(ARCHDIR)/crt0.S

CSRCS= $(wildcard $(SRCDIR)/*.c)

# sources/generic/ holds portable-C fallbacks for functions m68k instead
# gets from hand-written assembly (sources/arch/m68k/memset.S) or from
# sources/purec/*.s (memmove, via memcpy.c's memmove alias below) --
# neither of which exists for ARM or x86_64. Pull them in for ARM/x86_64:
# adding them unconditionally would duplicate-define memset against
# arch/m68k/memset.S for m68k builds. See kelihlodversson/pt-libc#5 --
# these were the first real symbols an actual GEMDOS ARM binary
# (pTOS's standalone emucon2.tos) needed at link time that toolchain-only
# verification (#2) never exercised.
ifneq (,$(filter $(ARCH_ARM),Y yes y)$(filter $(ARCH_X86_64),Y yes y))
CSRCS+= $(wildcard $(SRCDIR)/generic/memset.c $(SRCDIR)/generic/memcpy.c)
endif

# Architecture-specific assembly lives under sources/arch/<arch>/, kept apart
# from the portable C sources directly under sources/ (see sources/arch/arm/
# for the ARM equivalents, once ported). Object basenames must stay unique
# across the whole tree since ASRCS/CSRCS feed into the same flat objs/ dir.
ASRCS= $(filter-out crt0.S minicrt0.S elfcrt0.S, $(notdir $(wildcard $(ARCHDIR)/*.S)))

SRCDIR=sources

BUILDDIR=build

ifneq (,$(filter $(ONLY_68K),Y yes y)$(filter $(ARCH_ARM),Y yes y)$(filter $(ARCH_X86_64),Y yes y))
	# asume a multi-lib without flags ar m68000
	# NOTE \s?$ is important - gcc on Windows outputs \r\n-lineendings but MSYS's grep only accept \n -> \s eats \r
	# (also used for ARCH_ARM/x86_64: there is no per-CPU multilib fan-out for them
	# yet, so just build the toolchain's default-flags variant)
	MULTILIBDIRS := $(shell $(CC) -print-multi-lib | grep -E ';\s?$$' | sed -e "s/;.*//")
else
	MULTILIBDIRS := $(shell $(CC) -print-multi-lib | sed -e "s/;.*//")
	ifeq (,$(filter $(BUILD_FAST),Y yes y))
		MULTILIBDIRS := $(shell echo $(MULTILIBDIRS) | sed -e 's/\S*fastcall\S*/ /g')
	endif
	ifeq (,$(filter $(BUILD_CF),Y yes y))
		MULTILIBDIRS := $(shell echo $(MULTILIBDIRS) | sed -e 's/\S*m5475\S*/ /g')
	endif
	ifeq (,$(filter $(BUILD_SOFT_FLOAT),Y yes y))
		MULTILIBDIRS := $(shell echo $(MULTILIBDIRS) | sed -e 's/\S*soft-float\S*/ /g')
	endif
	ifeq (,$(filter $(BUILD_SHORT),Y yes y))
		MULTILIBDIRS := $(shell echo $(MULTILIBDIRS) | sed -e 's/\S*short\S*/ /g')
	endif
endif
MULTILIBFLAGS = $(shell $(CC) -print-multi-lib | grep '^$(1);' | sed -e 's/^.*;//' -e 's/@/ -/g')

LIBDIRS=$(patsubst %,$(BUILDDIR)/%,$(MULTILIBDIRS))
OBJDIRS=$(patsubst %,%/objs,$(LIBDIRS))

COBJS=$(patsubst $(SRCDIR)/%.o,%.o,$(patsubst %.c,%.o,$(CSRCS)))
AOBJS=$(patsubst %.S,%.o,$(ASRCS))
OBJS=$(COBJS) $(AOBJS)

IIO_OBJS = doprnt.o $(filter %printf.o, $(patsubst %,../%,$(OBJS)))

LIBC=libc.a
LIBIIO=libiiomini.a

LIBS=$(patsubst %,%/$(LIBC),$(LIBDIRS))
LIBSIIO=$(patsubst %,%/$(LIBIIO),$(LIBDIRS))
STARTUPS=$(patsubst %,%/crt0.o,$(OBJDIRS)) $(patsubst %,%/minicrt0.o,$(OBJDIRS))
ifneq (,$(filter Y yes y,$(ARCH_ARM) $(ARCH_X86_64) $(COMPILE_ELF)))
STARTUPS += $(patsubst %,%/elfcrt0.o,$(OBJDIRS))
endif

TESTS:= $(shell ls tests | grep -E -v '^(CVS)$$')

all: dirs libs startups tests
libs: $(LIBS) $(LIBSIIO)

dirs::
	$(Q)mkdir -p $(LIBDIRS) $(OBJDIRS)


startups: $(STARTUPS)

ifeq (,$(filter $(ONLY_68K),Y yes y)$(filter $(ARCH_ARM),Y yes y)$(filter $(ARCH_X86_64),Y yes y))
tests: libs startups
	$(Q)echo make tests
	$(Q)for i in $(TESTS); do if test -e tests/$$i/Makefile ; then $(MAKE) -C tests/$$i COMPILE_ELF=$(COMPILE_ELF) || { exit 1;} fi; done;
else
tests:
endif


clean:
	@rm -r$(v) $(patsubst %,$(BUILDDIR)/%,$(shell ls $(BUILDDIR)))
	@for i in $(TESTS); do if test -e tests/$$i/Makefile ; then $(MAKE) -C tests/$$i clean || { exit 1;} fi; done;

all:$(patsubst %,%/$(APP),$(TRGTDIRS))

#
# multilib flags
#
define MULTILIBFLAGS_TEMPLATE
$(BUILDDIR)/$(1)/%: CFLAGS += $(call MULTILIBFLAGS,$(1))
endef
$(foreach DIR,$(MULTILIBDIRS),$(eval $(call MULTILIBFLAGS_TEMPLATE,$(DIR))))

#
# generate pattern rules for multilib object files
#
define CC_TEMPLATE
$(1)/objs/iio/%.o:$(SRCDIR)/iio/%.c
	$(Q)echo "CC $$(@)"
	$(Q)$(CC) -MMD -MP -MF $$(@:.o=.d) $$(CFLAGS) $(INCLUDE) -c $$< -o $$@

$(1)/objs/%.o:$(SRCDIR)/%.c
	$(Q)echo "CC $$(@)"
	$(Q)$(CC) -MMD -MP -MF $$(@:.o=.d) $$(CFLAGS) $(INCLUDE) -c $$< -o $$@

$(1)/objs/%.o:$(ARCHDIR)/%.S
	$(Q)echo "CC $$(@)"
	$(Q)$(CC) -MMD -MP -MF $$(@:.o=.d) $$(CFLAGS) $(INCLUDE) -c $$< -o $$@

$(1)/%.o:$(ARCHDIR)/%.S
	$(Q)echo "CC $$(@)"
	$(Q)$(CC) -MMD -MP -MF $$(@:.o=.d) $$(CFLAGS) $(INCLUDE) -c $$< -o $$@
endef
$(foreach DIR,$(LIBDIRS),$(eval $(call CC_TEMPLATE,$(DIR))))
$(addsuffix /pthread_once.o,$(OBJDIRS)): CFLAGS += -fexceptions

$(BUILDDIR)/crt0.o: $(ARCHDIR)/crt0.S
	$(Q)echo "CC $(@)"
	$(Q)$(CC) -MMD -MP -MF $(@:.o=.d) $(CFLAGS) $(INCLUDE) -c $< -o $@

$(BUILDDIR)/minicrt0.o: $(ARCHDIR)/minicrt0.S
	$(Q)echo "CC $(@)"
	$(Q)$(CC) -MMD -MP -MF $(@:.o=.d) $(CFLAGS) $(INCLUDE) -c $< -o $@

#
# generate pattern rules for multilib archive
#
define ARC_TEMPLATE
$(1)_OBJS=$(patsubst %,$(1)/objs/%,$(OBJS))
$(1)/$(LIBC): $$($(1)_OBJS)
	$(Q)echo "AR $$@"
	$(Q)$(AR) cr $$@ $$?
	$(Q)$(RANLIB) $$@
LIBDEPEND+=$$($1_OBJS)
LIBSE+=$(1)/$(LIBC)

$(shell mkdir -p $(1)/objs/iio)
# sources/generic/*.o (see CSRCS above) land in objs/generic/ the same
# way sources/iio/*.o land in objs/iio/ -- both need this explicit
# mkdir since Make's pattern rules don't create their target directory.
$(shell mkdir -p $(1)/objs/generic)
$(1)_IIO_OBJS=$(patsubst %,$(1)/objs/iio/%,$(IIO_OBJS))
$(1)/$(LIBIIO): $$($(1)_IIO_OBJS)
	$(Q)echo "AR $$@"
	$(Q)$(AR) cr $$@ $$?
	$(Q)$(RANLIB) $$@
endef
$(foreach DIR,$(LIBDIRS),$(eval $(call ARC_TEMPLATE,$(DIR))))

.PHONY: release
release: all
	RELEASETAG=$$(git tag --contains | sed -e 's/v//' | sed -e 's/ //g') ;\
    RELEASEDIR=pt-libc-$$RELEASETAG ;\
	if [ "x$$RELEASETAG" != "x" ] ; then\
	    mkdir -p $$RELEASEDIR/lib ;\
	    cp -r include $$RELEASEDIR ;\
	    if [ -n "$(CMPT_DSO)" ]; then cp $(CMPT_DSOS) $(LIBC_DSOS) $$RELEASEDIR/lib || exit 1; fi ;\
	    for i in $(MULTILIBDIRS); do \
		    mkdir -p $$RELEASEDIR/lib/$$i ;\
	        cp $(BUILDDIR)/$$i/$(LIBC) $$RELEASEDIR/lib/$$i ;\
	        cp $(BUILDDIR)/$$i/objs/crt0.o $$RELEASEDIR/lib/$$i ;\
	    done ;\
		chown -R 0:0 $$RELEASEDIR/* ;\
		tar -C $$RELEASEDIR -cvzf $$RELEASEDIR.tar.gz . ;\
	    chmod 644 $$RELEASEDIR.tar.gz ;\
	fi ;\
	ls -l


DEPENDS := $(foreach dir,$(LIBDIRS), $(wildcard $(dir)/objs/*.d) $(wildcard $(dir)/objs/iio/*.d))

.PHONY: printvars tests
printvars:
	@$(foreach V,$(.VARIABLES),	$(if $(filter-out environment% default automatic, $(origin $V)),$(warning $V=$($V))))

install: all

ifeq (,$(PREFIX_FOR_INCLUDE))
PREFIX_FOR_INCLUDE =
endif
ifeq (,$(PREFIX_FOR_LIB))
PREFIX_FOR_LIB =
endif
ifeq (,$(PREFIX_FOR_STARTUP))
PREFIX_FOR_STARTUP =
endif

ifneq (,$(PREFIX)$(PREFIX_FOR_INCLUDE)$(PREFIX_FOR_LIB)$(PREFIX_FOR_STARTUP))
	ifneq (,$(DESTDIR))
		ERR := $(error Options DESTDIR and PREFIX[_FOR_(INCLUDE|LIB|STARTUP)] are mutually incompatible. Use either DESTDIR or PREFIX...)
	endif
	ifneq (,$(PREFIX))
		ifeq (,$(PREFIX_FOR_INCLUDE))
			PREFIX_FOR_INCLUDE = $(PREFIX)/include
		endif
		ifeq (,$(PREFIX_FOR_LIB))
			PREFIX_FOR_LIB = $(PREFIX)/lib
		endif
		ifeq (,$(PREFIX_FOR_STARTUP))
			PREFIX_FOR_STARTUP = $(PREFIX)/lib
		endif
	endif
else
	INSTALL_PREFIX = $(if $(strip $(DESTDIR)),$(DESTDIR)/usr,/usr/local/pt-libc/$(patsubst %-,%,$(notdir $(CROSSPREFIX))))
	PREFIX_FOR_INCLUDE = $(INSTALL_PREFIX)/include
	PREFIX_FOR_LIB = $(INSTALL_PREFIX)/lib
	PREFIX_FOR_STARTUP = $(INSTALL_PREFIX)/lib
endif

ifneq (,$(PREFIX_FOR_INCLUDE))
install : install-include
install-include:
	@mkdir -pv $(PREFIX_FOR_INCLUDE)
	@cp -av include/* $(PREFIX_FOR_INCLUDE)
endif

ifneq (,$(PREFIX_FOR_LIB))
install : install-libs
install-libs: libs
	@for i in $(MULTILIBDIRS); do \
		mkdir -pv $(PREFIX_FOR_LIB)/$$i; \
		cp -av $(BUILDDIR)/$$i/$(LIBC) $(BUILDDIR)/$$i/$(LIBIIO) $(PREFIX_FOR_LIB)/$$i; \
	done
endif

ifneq (,$(PREFIX_FOR_STARTUP))
install : install-startup
install-startup: startups
ifneq (,$(filter $(COMPILE_ELF),Y yes y))
	# the startup code is identical in all cases,
	# but for ELF we still have to install separate versions,
	# otherwise the linker will complain about incompatible machines
	@for i in $(MULTILIBDIRS); do \
		mkdir -pv $(PREFIX_FOR_STARTUP)/$$i; \
		cp -av $(BUILDDIR)/$$i/objs/crt0.o $(BUILDDIR)/$$i/objs/minicrt0.o $(BUILDDIR)/$$i/objs/elfcrt0.o $(PREFIX_FOR_STARTUP)/$$i; \
	done
else
	# for a.out, we can just use a single version
	@mkdir -pv $(PREFIX_FOR_STARTUP)
	@cp -av $(BUILDDIR)/objs/crt0.o $(BUILDDIR)/objs/minicrt0.o $(PREFIX_FOR_STARTUP)
ifneq (,$(filter Y yes y,$(ARCH_ARM) $(ARCH_X86_64)))
	@cp -av $(BUILDDIR)/objs/elfcrt0.o $(PREFIX_FOR_STARTUP)
endif
endif
endif

ifneq (clean,$(MAKECMDGOALS))
-include $(DEPENDS)
endif

include tools/libcmpt.mk
include tools/libc-so.mk
