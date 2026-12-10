#
# Generated Makefile - do not edit!
#
# Edit the Makefile in the project folder instead (../Makefile). Each target
# has a -pre and a -post target defined where you can add customized code.
#
# This makefile implements configuration specific macros and targets.


# Include project Makefile
ifeq "${IGNORE_LOCAL}" "TRUE"
# do not include local makefile. User is passing all local related variables already
else
include Makefile
# Include makefile containing local settings
ifeq "$(wildcard nbproject/Makefile-local-default.mk)" "nbproject/Makefile-local-default.mk"
include nbproject/Makefile-local-default.mk
endif
endif

# Environment
MKDIR=gnumkdir -p
RM=rm -f 
MV=mv 
CP=cp 

# Macros
CND_CONF=default
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
IMAGE_TYPE=debug
OUTPUT_SUFFIX=elf
DEBUGGABLE_SUFFIX=elf
FINAL_IMAGE=dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}
else
IMAGE_TYPE=production
OUTPUT_SUFFIX=hex
DEBUGGABLE_SUFFIX=elf
FINAL_IMAGE=dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}
endif

ifeq ($(COMPARE_BUILD), true)
COMPARISON_BUILD=-mafrlcsj
else
COMPARISON_BUILD=
endif

ifdef SUB_IMAGE_ADDRESS

else
SUB_IMAGE_ADDRESS_COMMAND=
endif

# Object Directory
OBJECTDIR=build/${CND_CONF}/${IMAGE_TYPE}

# Distribution Directory
DISTDIR=dist/${CND_CONF}/${IMAGE_TYPE}

# Source Files Quoted if spaced
SOURCEFILES_QUOTED_IF_SPACED=../../firmware/common/board.c ../../firmware/common/protocol.c ../../firmware/common/notes.c ../../firmware/controller/main.c ../../firmware/common/pitch.c ../../firmware/common/game.c ../../firmware/controller/lcd.c

# Object Files Quoted if spaced
OBJECTFILES_QUOTED_IF_SPACED=${OBJECTDIR}/_ext/72069345/board.p1 ${OBJECTDIR}/_ext/72069345/protocol.p1 ${OBJECTDIR}/_ext/72069345/notes.p1 ${OBJECTDIR}/_ext/1010159312/main.p1 ${OBJECTDIR}/_ext/72069345/pitch.p1 ${OBJECTDIR}/_ext/72069345/game.p1 ${OBJECTDIR}/_ext/1010159312/lcd.p1
POSSIBLE_DEPFILES=${OBJECTDIR}/_ext/72069345/board.p1.d ${OBJECTDIR}/_ext/72069345/protocol.p1.d ${OBJECTDIR}/_ext/72069345/notes.p1.d ${OBJECTDIR}/_ext/1010159312/main.p1.d ${OBJECTDIR}/_ext/72069345/pitch.p1.d ${OBJECTDIR}/_ext/72069345/game.p1.d ${OBJECTDIR}/_ext/1010159312/lcd.p1.d

# Object Files
OBJECTFILES=${OBJECTDIR}/_ext/72069345/board.p1 ${OBJECTDIR}/_ext/72069345/protocol.p1 ${OBJECTDIR}/_ext/72069345/notes.p1 ${OBJECTDIR}/_ext/1010159312/main.p1 ${OBJECTDIR}/_ext/72069345/pitch.p1 ${OBJECTDIR}/_ext/72069345/game.p1 ${OBJECTDIR}/_ext/1010159312/lcd.p1

# Source Files
SOURCEFILES=../../firmware/common/board.c ../../firmware/common/protocol.c ../../firmware/common/notes.c ../../firmware/controller/main.c ../../firmware/common/pitch.c ../../firmware/common/game.c ../../firmware/controller/lcd.c


CFLAGS=
ASFLAGS=
LDLIBSOPTIONS=

############# Tool locations ##########################################
# If you copy a project from one host to another, the path where the  #
# compiler is installed may be different.                             #
# If you open this project with MPLAB X in the new host, this         #
# makefile will be regenerated and the paths will be corrected.       #
#######################################################################
# fixDeps replaces a bunch of sed/cat/printf statements that slow down the build
FIXDEPS=fixDeps

.build-conf:  ${BUILD_SUBPROJECTS}
ifneq ($(INFORMATION_MESSAGE), )
	@echo $(INFORMATION_MESSAGE)
endif
	${MAKE}  -f nbproject/Makefile-default.mk dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}

MP_PROCESSOR_OPTION=18F4520
# ------------------------------------------------------------------------------------
# Rules for buildStep: compile
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
${OBJECTDIR}/_ext/72069345/board.p1: ../../firmware/common/board.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/board.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/board.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -D__DEBUG=1  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/board.p1 ../../firmware/common/board.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/board.d ${OBJECTDIR}/_ext/72069345/board.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/board.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/72069345/protocol.p1: ../../firmware/common/protocol.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/protocol.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/protocol.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -D__DEBUG=1  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/protocol.p1 ../../firmware/common/protocol.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/protocol.d ${OBJECTDIR}/_ext/72069345/protocol.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/protocol.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/72069345/notes.p1: ../../firmware/common/notes.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/notes.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/notes.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -D__DEBUG=1  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/notes.p1 ../../firmware/common/notes.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/notes.d ${OBJECTDIR}/_ext/72069345/notes.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/notes.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/1010159312/main.p1: ../../firmware/controller/main.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1010159312" 
	@${RM} ${OBJECTDIR}/_ext/1010159312/main.p1.d 
	@${RM} ${OBJECTDIR}/_ext/1010159312/main.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -D__DEBUG=1  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/1010159312/main.p1 ../../firmware/controller/main.c 
	@-${MV} ${OBJECTDIR}/_ext/1010159312/main.d ${OBJECTDIR}/_ext/1010159312/main.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/1010159312/main.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/72069345/pitch.p1: ../../firmware/common/pitch.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/pitch.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/pitch.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -D__DEBUG=1  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/pitch.p1 ../../firmware/common/pitch.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/pitch.d ${OBJECTDIR}/_ext/72069345/pitch.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/pitch.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/72069345/game.p1: ../../firmware/common/game.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/game.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/game.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -D__DEBUG=1  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/game.p1 ../../firmware/common/game.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/game.d ${OBJECTDIR}/_ext/72069345/game.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/game.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/1010159312/lcd.p1: ../../firmware/controller/lcd.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1010159312" 
	@${RM} ${OBJECTDIR}/_ext/1010159312/lcd.p1.d 
	@${RM} ${OBJECTDIR}/_ext/1010159312/lcd.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -D__DEBUG=1  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/1010159312/lcd.p1 ../../firmware/controller/lcd.c 
	@-${MV} ${OBJECTDIR}/_ext/1010159312/lcd.d ${OBJECTDIR}/_ext/1010159312/lcd.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/1010159312/lcd.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
else
${OBJECTDIR}/_ext/72069345/board.p1: ../../firmware/common/board.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/board.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/board.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/board.p1 ../../firmware/common/board.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/board.d ${OBJECTDIR}/_ext/72069345/board.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/board.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/72069345/protocol.p1: ../../firmware/common/protocol.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/protocol.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/protocol.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/protocol.p1 ../../firmware/common/protocol.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/protocol.d ${OBJECTDIR}/_ext/72069345/protocol.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/protocol.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/72069345/notes.p1: ../../firmware/common/notes.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/notes.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/notes.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/notes.p1 ../../firmware/common/notes.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/notes.d ${OBJECTDIR}/_ext/72069345/notes.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/notes.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/1010159312/main.p1: ../../firmware/controller/main.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1010159312" 
	@${RM} ${OBJECTDIR}/_ext/1010159312/main.p1.d 
	@${RM} ${OBJECTDIR}/_ext/1010159312/main.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/1010159312/main.p1 ../../firmware/controller/main.c 
	@-${MV} ${OBJECTDIR}/_ext/1010159312/main.d ${OBJECTDIR}/_ext/1010159312/main.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/1010159312/main.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/72069345/pitch.p1: ../../firmware/common/pitch.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/pitch.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/pitch.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/pitch.p1 ../../firmware/common/pitch.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/pitch.d ${OBJECTDIR}/_ext/72069345/pitch.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/pitch.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/72069345/game.p1: ../../firmware/common/game.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/72069345" 
	@${RM} ${OBJECTDIR}/_ext/72069345/game.p1.d 
	@${RM} ${OBJECTDIR}/_ext/72069345/game.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/72069345/game.p1 ../../firmware/common/game.c 
	@-${MV} ${OBJECTDIR}/_ext/72069345/game.d ${OBJECTDIR}/_ext/72069345/game.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/72069345/game.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
${OBJECTDIR}/_ext/1010159312/lcd.p1: ../../firmware/controller/lcd.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1010159312" 
	@${RM} ${OBJECTDIR}/_ext/1010159312/lcd.p1.d 
	@${RM} ${OBJECTDIR}/_ext/1010159312/lcd.p1 
	${MP_CC} $(MP_EXTRA_CC_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -c  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -DXPRJ_default=$(CND_CONF)  -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits $(COMPARISON_BUILD)  -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8     -o ${OBJECTDIR}/_ext/1010159312/lcd.p1 ../../firmware/controller/lcd.c 
	@-${MV} ${OBJECTDIR}/_ext/1010159312/lcd.d ${OBJECTDIR}/_ext/1010159312/lcd.p1.d 
	@${FIXDEPS} ${OBJECTDIR}/_ext/1010159312/lcd.p1.d $(SILENT) -rsi ${MP_CC_DIR}../  
	
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: assemble
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
else
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: assembleWithPreprocess
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
else
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: link
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}: ${OBJECTFILES}  nbproject/Makefile-${CND_CONF}.mk    
	@${MKDIR} dist/${CND_CONF}/${IMAGE_TYPE} 
	${MP_CC} $(MP_EXTRA_LD_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -Wl,-Map=dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.map  -D__DEBUG=1  -DXPRJ_default=$(CND_CONF)  -Wl,--defsym=__MPLAB_BUILD=1  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8 -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto        $(COMPARISON_BUILD) -Wl,--memorysummary,dist/${CND_CONF}/${IMAGE_TYPE}/memoryfile.xml -o dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.${DEBUGGABLE_SUFFIX}  ${OBJECTFILES_QUOTED_IF_SPACED}     
	@${RM} dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.hex 
	
else
dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}: ${OBJECTFILES}  nbproject/Makefile-${CND_CONF}.mk   
	@${MKDIR} dist/${CND_CONF}/${IMAGE_TYPE} 
	${MP_CC} $(MP_EXTRA_LD_PRE) -mcpu=$(MP_PROCESSOR_OPTION) -Wl,-Map=dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.map  -DXPRJ_default=$(CND_CONF)  -Wl,--defsym=__MPLAB_BUILD=1  -fno-short-double -fno-short-float -memi=wordwrite -O2 -fasmfile -maddrqual=ignore -xassembler-with-cpp -mwarn=-3 -Wa,-a -msummary=-psect,-class,+mem,-hex,-file  -ginhx032 -Wl,--data-init -mno-keep-startup -mno-download -mdefault-config-bits -mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8 -std=c99 -gdwarf-3 -mstack=compiled:auto:auto:auto     $(COMPARISON_BUILD) -Wl,--memorysummary,dist/${CND_CONF}/${IMAGE_TYPE}/memoryfile.xml -o dist/${CND_CONF}/${IMAGE_TYPE}/Controller.X.${IMAGE_TYPE}.${DEBUGGABLE_SUFFIX}  ${OBJECTFILES_QUOTED_IF_SPACED}     
	
endif


# Subprojects
.build-subprojects:


# Subprojects
.clean-subprojects:

# Clean Targets
.clean-conf: ${CLEAN_SUBPROJECTS}
	${RM} -r build/default
	${RM} -r dist/default

# Enable dependency checking
.dep.inc: .depcheck-impl

DEPFILES=$(shell mplabwildcard ${POSSIBLE_DEPFILES})
ifneq (${DEPFILES},)
include ${DEPFILES}
endif
