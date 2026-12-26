#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITPRO)/libnx/switch_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# DATA is a list of directories containing data files
# INCLUDES is a list of directories containing header files
#---------------------------------------------------------------------------------
TARGET		:=	HajinTV
BUILD		:=	build
SOURCES		:=	source
DATA		:=
INCLUDES	:=	source
ROMFS		:=	romfs

#---------------------------------------------------------------------------------
# Application metadata for NACP / NRO
#---------------------------------------------------------------------------------
export APP_TITLE	:=	HajinTV
export APP_AUTHOR	:=	Hajin
export APP_VERSION	:=	5.2.0
ICON		:=	icon.jpg

#---------------------------------------------------------------------------------
# Explicitly define devkitPro Switch portlibs and libnx roots
#---------------------------------------------------------------------------------
PORTLIBS	:=	$(DEVKITPRO)/portlibs/switch
LIBNX		:=	$(DEVKITPRO)/libnx
LIBDIRS		:=	$(PORTLIBS) $(LIBNX)

export PATH := $(PORTLIBS)/bin:$(DEVKITPRO)/tools/bin:$(DEVKITPRO)/devkitA64/bin:$(PATH)
export PKG_CONFIG_PATH := $(PORTLIBS)/lib/pkgconfig
export PKG_CONFIG_LIBDIR := $(PORTLIBS)/lib/pkgconfig

PKG_CONFIG	:=	$(firstword $(wildcard \
				$(PORTLIBS)/bin/aarch64-none-elf-pkg-config \
				$(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-pkg-config \
				/usr/bin/pkg-config) pkg-config)

# Topological dependency order: dependents before dependencies
PKG_DEPS	:=	SDL2_ttf sdl2 libcurl libavformat libavcodec libswscale libswresample libavutil

PORT_CFLAGS	:=	$(shell PKG_CONFIG_LIBDIR=$(PORTLIBS)/lib/pkgconfig PKG_CONFIG_PATH=$(PORTLIBS)/lib/pkgconfig $(PKG_CONFIG) --cflags $(PKG_DEPS))
PORT_LIBS	:=	$(shell PKG_CONFIG_LIBDIR=$(PORTLIBS)/lib/pkgconfig PKG_CONFIG_PATH=$(PORTLIBS)/lib/pkgconfig $(PKG_CONFIG) --static --libs $(PKG_DEPS))

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH		:=	-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE

CFLAGS		=	-g -Wall -O2 -ffunction-sections \
				$(ARCH) $(DEFINES) $(PORT_CFLAGS) \
				-I$(TOPDIR)/source -I$(PORTLIBS)/include -I$(PORTLIBS)/include/SDL2 -I$(LIBNX)/include \
				$(INCLUDE) -D__SWITCH__

CXXFLAGS	=	$(CFLAGS) -std=gnu++17

ASFLAGS		:=	-g $(ARCH)
LDFLAGS		=	-specs=$(LIBNX)/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map) -Wl,--gc-sections

# Wrap static portlibs in --start-group/--end-group to resolve transitive/cyclic deps
LIBS		:=	-Wl,--start-group $(PORT_LIBS) -lnx -lm -Wl,--end-group

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
					$(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES))
export OFILES_SRC	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES		:=	$(OFILES_BIN) $(OFILES_SRC)
export HFILES_BIN	:=	$(addsuffix .h,$(subst .,_,$(BINFILES)))

export INCLUDE		:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
						$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
						-I$(CURDIR)/$(BUILD)

export LIBPATHS		:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export BUILD_EXEFS_SRC := $(TOPDIR)/$(EXEFS_SRC)

ifeq ($(strip $(ICON)),)
	icons := $(wildcard *.jpg)
	ifneq (,$(findstring $(TARGET).jpg,$(icons)))
		export APP_ICON := $(TOPDIR)/$(TARGET).jpg
	else
		ifneq (,$(findstring icon.jpg,$(icons)))
			export APP_ICON := $(TOPDIR)/icon.jpg
		else
			ifneq (,$(wildcard $(LIBNX)/default_icon.jpg))
				export APP_ICON := $(LIBNX)/default_icon.jpg
			endif
		endif
	endif
else
	export APP_ICON := $(TOPDIR)/$(ICON)
endif

ifeq ($(strip $(NO_ICON)),)
	ifneq ($(strip $(APP_ICON)),)
		export NROFLAGS += --icon=$(APP_ICON)
	endif
endif

ifeq ($(strip $(NO_NACP)),)
	export NROFLAGS += --nacp=$(CURDIR)/$(TARGET).nacp
endif

ifneq ($(APP_TITLEID),)
	export NACPFLAGS += --titleid=$(APP_TITLEID)
endif

ifneq ($(ROMFS),)
	export NROFLAGS += --romfsdir=$(CURDIR)/$(ROMFS)
endif

.PHONY: $(BUILD) clean all

#---------------------------------------------------------------------------------
all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).nro $(TARGET).nacp $(TARGET).elf $(TARGET).map

#---------------------------------------------------------------------------------
else

.PHONY: all

DEPENDS	:=	$(OFILES:.o=.d)

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
all	:	$(OUTPUT).nro

$(OUTPUT).nro	:	$(OUTPUT).elf $(OUTPUT).nacp

$(OUTPUT).elf	:	$(OFILES)

$(OFILES_SRC)	: $(HFILES_BIN)

#---------------------------------------------------------------------------------
# you need a rule like this for each extension you use as binary data
#---------------------------------------------------------------------------------
%.bin.o	%_bin.h :	%.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
