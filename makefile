# Configuration
SRL_MAX_TEXTURES = 512          # Number of VDP1 texture slots (memory-optimized for Saturn)
SRL_MODE = NTSC                 # Valid options are PAL or NTSC
SRL_HIGH_RES = 0                # 480i mode
SRL_FRAMERATE = 0               # Framerate control (0=dynamic VDP1 double-buffer, 1=fixed, 2=30fps, etc.)
SRL_MAX_CD_BACKGROUND_JOBS = 1  # Maximum number of files GFS can open at once
SRL_MAX_CD_FILES = 256          # 91 files currently; leaves safe directory headroom
SRL_MAX_CD_RETRIES = 5          # Number of times to retry on unsuccessful read
SRL_MALLOC_METHOD = TLSF        # Allocation method: TLSF or SIMPLE are supported.

# Sound driver specific configuration
SRL_USE_SGL_SOUND_DRIVER = 1    # Set to 1 if you want to use SGL sound driver, this will copy necessary files into the CD folder
SRL_ENABLE_FREQ_ANALYSIS = 1    # Set to 1 if you want to enable frequency analysis for CD audio, this will load a DSP program into effect slot 1, SGL sound driver must be enabled

# SGL configuration
# WorkArea is fixed at 0x060C0000; TransList at 0x060FB800 (~238 KB max).
# Keep WorkArea below TransList at 0x060FB800 with explicit safety margin.
SGL_MAX_VERTICES = 2500
SGL_MAX_POLYGONS = 2000
SGL_MAX_EVENTS = 64             # Number of events that can be used
SGL_MAX_WORKS = 64              # Number of works that can be used

# Physics POC mode:
#   1 = desliga o fluxo principal e roda um mini-circuito sintetico de fisica.
#   0 = mantem o fluxo principal do jogo.
PHYSICS_POC_MODE ?= 1
AUDIO_PROFILE ?= 1
# Detailed Master-frame phase telemetry (HUD rows M/P/L and long-stall capture).
# Enable with make MASTER_FRAME_PHASE_TELEMETRY=1 when profiling.
MASTER_FRAME_PHASE_TELEMETRY ?= 0
# Media/pico de faces da pista e carros a cada 10 segundos (1=mostrar).
VDP1_POLY10_TELEMETRY ?= 1
# 1 = performance-only diagnostic HUD; hides car/path/ground-position readouts.
# Use 0 to restore the older development overlays.
PERFORMANCE_TELEMETRY_ONLY ?= 1
SPEEDOMETER_HUD ?= 1
GAME_MENU_ENABLED ?= 1
# 1 = Auto Lap drives the normal car physics from PATH.NYA; 0 = legacy
# direct-pose route stepper for A/B diagnosis. No geometry rebuild required.
AUTO_LAP_PHYSICS_DRIVER ?= 1
# Populate PATH.NYA side rails (0 and 2) for Auto Lap NPC pose-followers.
# Default OFF: NPC LWR/HWR work regressed Auto Lap start (fail:2 / car stuck).
# NPC side-rail physical drivers + mesh. Disable: make AUTO_LAP_NPC_RAILS=0
AUTO_LAP_NPC_RAILS ?= 1
# 1 = omit NPC runtime .text (track/Auto Lap boot). 0 = full NPC after heap OK.
# 0 = mesh CAR1 no NPC; 1 = pose/cruzes only (menos .text)
AUTO_LAP_NPC_SLIM ?= 0
# Numero de NPCs no autolap em trilhos (0..19), alem do carro principal.
# Recompile tudo ao alterar: make -B build AUTO_LAP_RAIL_NPC_COUNT=5
AUTO_LAP_RAIL_NPC_COUNT ?= 19
# Perfil A/B do autolap em trilhos: 1 mostra tempos e contadores.
AUTO_LAP_RAIL_PROFILE ?= 1
# 0 desativa apenas desenho dos NPCs no modo trilhos; simulacao continua.
AUTO_LAP_RAIL_NPC_RENDER ?= 1
# LOD dos carros fora do foco no autolap em trilhos: distancias em segmentos.
# Abaixo de LOD2 usa LOD1; de LOD2 ate antes de LOD3 usa LOD2.
# 0 e 5: todos comecam em LOD2 e mudam para LOD3 aos 5 segmentos.
AUTO_LAP_CAR_LOD2_SEGMENTS ?= 0
AUTO_LAP_CAR_LOD3_SEGMENTS ?= 3
# 1 = show rail movement diagnostics and NPC pose markers; 0 = hide them.
# Recompile after changing: make -B build AUTO_LAP_RAIL_HEADING_DIAG=1
AUTO_LAP_RAIL_HEADING_DIAG ?= 0
# Voltas cronometradas do Time Attack (1..12). Futuramente ajustavel no menu.
TIME_ATTACK_LAPS ?= 3
# Temporarily disable the minimap while exposing runtime diagnostics.
# Re-enable with: make MINIMAP_HUD=1
MINIMAP_HUD ?= 1
# Memory-pool readout sampled every ten seconds; set to 0 for release builds.
PHYS_ENABLE_MEM10_OVERLAY ?= 0
# Emit detailed memory/texture state only when a tail segment is soft-admitted.
TRACK_FAILURE_TELEMETRY ?= 0
# Sample named track-stage LWR deltas; disable after the long-run diagnosis.
TRACK_LWR_STAGE_TRACE ?= 0
# Fase C calibration: HUD peak face/vert used vs capacity per window segment.
TRACK_SEG_CAP_TELEMETRY ?= 0
# Gouraud baked da pista desativado: as texturas atuais usam Paletted16,
# mas o VDP1 so aplica Gouraud corretamente a texturas RGB555.
# Reativar apenas apos migrar as texturas iluminadas para RGB555.
TRACK_BAKED_LIGHTING ?= 0
# B2: Cart slack required after TCOL load (KiB). Default 64 (legacy was 128).
# Override: make TRACK_CART_RESERVE_AFTER_TCOL_KIB=128
TRACK_CART_RESERVE_AFTER_TCOL_KIB ?= 64

# Visible track residency. Override at build time, for example:
# make TRACK_LOD0_SEGMENTS=3 TRACK_LOD1_SEGMENTS=8 TRACK_LOD2_SEGMENTS=6
# lod_0: detailed GEO + 64x64; lod_1: lighter GEO + 64x64;
# lod_2: lighter GEO + 32x32. Their sum is the visible window size.
# := prevents stale shell env from forcing 0/10/10.
# Keep the project LOD window as configured (do not change for resource A/B).
TRACK_LOD0_SEGMENTS := 0
TRACK_LOD1_SEGMENTS := 20
TRACK_LOD2_SEGMENTS := 0

# Extra compile flags ??? two profiles:
#   make                      ??? debug (default): LWR stage tracing enabled
#   make BUILD_PROFILE=perf   ??? perf: tracing disabled, cleanest LWR baseline
# Walls ON again via TCOL-only ??4 (GEO wall path stays gated off when TCOL valid).
# Soft wheel plant retained from stabilization A/B. MEM10 is on by default for
# runtime memory diagnosis and can be disabled with PHYS_ENABLE_MEM10_OVERLAY=0.
ifeq ($(BUILD_PROFILE),perf)
SRL_CUSTOM_CCFLAGS = -DPHYSICS_POC_MODE=$(PHYSICS_POC_MODE) -DAUDIO_PROFILE=$(AUDIO_PROFILE) -DPHYS_SATURN_LOW_COST=1 -DPHYS_WALL_COLLISION_RUNTIME=1 -DPHYS_WHEEL_STRICT_SURFACE=0 -DPHYS_ENABLE_MEM10_OVERLAY=$(PHYS_ENABLE_MEM10_OVERLAY) -DTRACK_FAILURE_TELEMETRY=$(TRACK_FAILURE_TELEMETRY) -DTRACK_LWR_STAGE_TRACE=$(TRACK_LWR_STAGE_TRACE) -DTRACK_SEG_CAP_TELEMETRY=$(TRACK_SEG_CAP_TELEMETRY)
else
SRL_CUSTOM_CCFLAGS = -DPHYSICS_POC_MODE=$(PHYSICS_POC_MODE) -DAUDIO_PROFILE=$(AUDIO_PROFILE) -DPHYS_SATURN_LOW_COST=1 -DPHYS_WALL_COLLISION_RUNTIME=1 -DPHYS_WHEEL_STRICT_SURFACE=0 -DPHYS_ENABLE_MEM10_OVERLAY=$(PHYS_ENABLE_MEM10_OVERLAY) -DTRACK_FAILURE_TELEMETRY=$(TRACK_FAILURE_TELEMETRY) -DTRACK_LWR_STAGE_TRACE=$(TRACK_LWR_STAGE_TRACE) -DTRACK_SEG_CAP_TELEMETRY=$(TRACK_SEG_CAP_TELEMETRY)
endif
SRL_CUSTOM_CCFLAGS += -DTRACK_LOD0_SEGMENTS=$(TRACK_LOD0_SEGMENTS) -DTRACK_LOD1_SEGMENTS=$(TRACK_LOD1_SEGMENTS) -DTRACK_LOD2_SEGMENTS=$(TRACK_LOD2_SEGMENTS)
SRL_CUSTOM_CCFLAGS += -DTRACK_CART_RESERVE_AFTER_TCOL_KIB=$(TRACK_CART_RESERVE_AFTER_TCOL_KIB)
SRL_CUSTOM_CCFLAGS += -DTRACK_BAKED_LIGHTING=$(TRACK_BAKED_LIGHTING)
SRL_CUSTOM_CCFLAGS += -DMASTER_FRAME_PHASE_TELEMETRY=$(MASTER_FRAME_PHASE_TELEMETRY)
SRL_CUSTOM_CCFLAGS += -DVDP1_POLY10_TELEMETRY=$(VDP1_POLY10_TELEMETRY)
SRL_CUSTOM_CCFLAGS += -DPERFORMANCE_TELEMETRY_ONLY=$(PERFORMANCE_TELEMETRY_ONLY)
SRL_CUSTOM_CCFLAGS += -DSPEEDOMETER_HUD=$(SPEEDOMETER_HUD)
SRL_CUSTOM_CCFLAGS += -DGAME_MENU_ENABLED=$(GAME_MENU_ENABLED)
SRL_CUSTOM_CCFLAGS += -DAUTO_LAP_PHYSICS_DRIVER=$(AUTO_LAP_PHYSICS_DRIVER)
SRL_CUSTOM_CCFLAGS += -DAUTO_LAP_NPC_RAILS=$(AUTO_LAP_NPC_RAILS)
SRL_CUSTOM_CCFLAGS += -DAUTO_LAP_NPC_SLIM=$(AUTO_LAP_NPC_SLIM)
SRL_CUSTOM_CCFLAGS += -DAUTO_LAP_RAIL_NPC_COUNT=$(AUTO_LAP_RAIL_NPC_COUNT)
SRL_CUSTOM_CCFLAGS += -DAUTO_LAP_RAIL_PROFILE=$(AUTO_LAP_RAIL_PROFILE) -DAUTO_LAP_RAIL_NPC_RENDER=$(AUTO_LAP_RAIL_NPC_RENDER)
SRL_CUSTOM_CCFLAGS += -DAUTO_LAP_CAR_LOD2_SEGMENTS=$(AUTO_LAP_CAR_LOD2_SEGMENTS) -DAUTO_LAP_CAR_LOD3_SEGMENTS=$(AUTO_LAP_CAR_LOD3_SEGMENTS)
SRL_CUSTOM_CCFLAGS += -DAUTO_LAP_RAIL_HEADING_DIAG=$(AUTO_LAP_RAIL_HEADING_DIAG)
SRL_CUSTOM_CCFLAGS += -DTIME_ATTACK_LAPS=$(TIME_ATTACK_LAPS)
SRL_CUSTOM_CCFLAGS += -DMINIMAP_HUD=$(MINIMAP_HUD)

# Disk name
CD_NAME = Interlagos_racing

# Default ISO/CUE/BIN/ELF/MAP output. Override still allowed, e.g.:
#   make BUILD_DROP=./BuildDrop_b2_tcol
BUILD_DROP ?= C:/saturn/SaturnRingLib-main/Projects/Interlagos_racing/BuildDrop
# Find all .c and .cxx files
SOURCES = $(patsubst ./%,%,$(shell find src/ -name '*.c'))
SOURCES += $(patsubst ./%,%,$(shell find src/ -name '*.cxx'))

# Include shared makefile
SDK_ROOT = ../../saturnringlib
include $(SDK_ROOT)/shared.mk

# The Auto Lap controller is header-heavy and resides in main.cxx. Keep its
# code compact so the High Work RAM heap still begins below SGL's work area.
# -Os comes after the shared -O2 and only affects this translation unit.
src/main.o: CCFLAGS += -Os

# Re-bake both map assets once per build. The game uses only MPILUT.BIN at
# runtime; NumPy/ICP work stays on the host, never on either SH-2.
.PHONY: minimap_assets
minimap_assets: cd/data/TCOL.BIN cd/data/mpint.tga tools/generate_minimap_assets.py
	python tools/generate_minimap_assets.py

build: minimap_assets
create_iso: minimap_assets

# The Time Attack image atlas includes the original speedometer art. Regenerate
# it whenever either source changes, without rebaking track segments.
cd/data/TAHUD.TGA: cd/data/SPDHUD.TGA tools/assets/time_attack/TA_EXTRA.svg tools/assets/time_attack/generate.ps1
	powershell -NoProfile -ExecutionPolicy Bypass -File tools/assets/time_attack/generate.ps1

build: cd/data/TAHUD.TGA
create_iso: cd/data/TAHUD.TGA
