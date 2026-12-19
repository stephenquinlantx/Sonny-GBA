TARGET      := sonny_gba
BUILD       := build
LIBBUTANO   := ../butano/butano
ifndef LIBBUTANOABS
    export LIBBUTANOABS := $(abspath $(LIBBUTANO))
endif
PYTHON      := python3
SOURCES     := src
INCLUDES    := include
GRAPHICS    := graphics
AUDIO       := audio
ROMTITLE    := SONNY GBA
ROMCODE     := SNYG

include $(LIBBUTANOABS)/butano.mak
