@;--------------------------------------------------------------------
	@; In ROM: the kernel only copies this onto the end of each game it patches.
	.section   	.text.rts_patch,"ax",%progbits
		
	.global  RTS_ReplaceIRQ_start
	.global  RTS_ReplaceIRQ_end
	.global  RTS_Return_address_L
	.global  RTS_Sleep_key
	.global  RTS_Reset_key
	.global  ingamemenu_now		@; for the test ROMs in sim/ingame
	.global  RTS_irq			@; the same
	@;.global  RTS_Wakeup_key
	.global	 RTS_switch
	.global	 RTS_resume
	.global	 Cheat_count
	.global	 CHEAT
	.global  no_CHEAT_end
	@;.global  ASCII
	
REG_BASE		= 0x4000000
REG_DISPCNT		= 0x00
REG_DISPSTAT	= 0x04
REG_VCOUNT		= 0x06
REG_BG0CNT		= 0x08
REG_BG1CNT		= 0x0A
REG_BG2CNT		= 0x0C
REG_BG3CNT		= 0x0E
REG_BG0HOFS		= 0x10
REG_BG0VOFS		= 0x12
REG_BG1HOFS		= 0x14
REG_BG1VOFS		= 0x16
REG_BG2HOFS		= 0x18
REG_BG2VOFS		= 0x1A
REG_BG3HOFS		= 0x1C
REG_BG3VOFS		= 0x1E
REG_WIN0H		= 0x40
REG_WIN1H		= 0x42
REG_WIN0V		= 0x44
REG_WIN1V		= 0x46
REG_WININ		= 0x48
REG_WINOUT		= 0x4A
REG_BLDCNT		= 0x50
REG_BLDALPHA	= 0x52
REG_BLDY		= 0x54
REG_SOUND1CNT_L	= 0x60
REG_SOUND1CNT_H	= 0x62
REG_SOUND1CNT_X	= 0x64
REG_SOUND2CNT_L	= 0x68
REG_SOUND2CNT_H	= 0x6C
REG_SOUND3CNT_L	= 0x70
REG_SOUND3CNT_H	= 0x72
REG_SOUND3CNT_X	= 0x74
REG_SOUND4CNT_L	= 0x78
REG_SOUND4CNT_H	= 0x7c
REG_SOUNDCNT_L		= 0x80
REG_SOUND2CNT_H		= 0x82
REG_SOUNDCNT_X		= 0x84
REG_SOUNDBIAS		= 0x88
REG_WAVE_RAM0_L		= 0x90
REG_FIFO_A_L	= 0xA0
REG_FIFO_A_H	= 0xA2
REG_FIFO_B_L	= 0xA4
REG_FIFO_B_H	= 0xA6
REG_DM0SAD		= 0xB0
REG_DM0DAD		= 0xB4
REG_DM0CNT_L	= 0xB8
REG_DM0CNT_H	= 0xBA
REG_DM1SAD		= 0xBC
REG_DM1DAD		= 0xC0
REG_DM1CNT_L	= 0xC4
REG_DM1CNT_H	= 0xC6
REG_DM2SAD		= 0xC8
REG_DM2DAD		= 0xCC
REG_DM2CNT_L	= 0xD0
REG_DM2CNT_H	= 0xD2
REG_DM3SAD		= 0xD4
REG_DM3DAD		= 0xD8
REG_DM3CNT_L	= 0xDC
REG_DM3CNT_H	= 0xDE
REG_TM0D		= 0x100
REG_TM0CNT		= 0x102
REG_IE			= 0x200
REG_IF			= 0x202
REG_P1			= 0x130
REG_P1CNT		= 0x132
REG_WAITCNT		= 0x204

@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;	
	.arm
RTS_ReplaceIRQ_start:
	MOV             R0, #0x4000000
	ADR             R1, RTS_irq
	STR             R1, [R0,#-4] @; 0x3FFFFFC = RTS_irq;
	LDR             R0, =0x12345678
	BX              R0
	.align
RTS_Return_address_L:
	.ltorg 			@;return address need modify
@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
spend_0x80:
	.word 0x0203FE00   @; default
@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
RTS_irq:
	LDR			R1, [R0,#0x200]
	TST			R1, #0x10000
	TSTEQ		R1, #0x10000000
	LDREQ		PC, [R0,#-0xC]			@;old_interrupt_handler

	ldr 		r2,[r0,#REG_P1]
	bic 		r2,r2,#0xFF000000
	bic 		r2,r2,#0x00FF0000
	
	@;check ingamemenu
	ldr		r3,RTS_Reset_key
	cmp 		r2,r3		
	bne			check_sleep	
	@;----------------------
	ldr		r12,spend_0x80
	stmia		r12!,{r4-r11,sp,lr} @;0x0
	mrs	 		r2,SPSR
	stmia		r12!,{r2}       @;0x4
	
	stmfd   SP!, {LR}  			@;0x4000000,	
	bl 			ingamemenu_now	
	ldmfd   SP!, {LR}
	@;----------------------
	@;check sleep
check_sleep:
	ldr		r3,RTS_Sleep_key
	cmp 		r2,r3 			
	beq 		sleep_now
	
	@;check cheat
	ldr		r2,CheatONOFF
	ldr 		r2,[r2] @	
	cmp 		r2,#1
	bne 		nocheat
	stmfd   SP!, {r4-r6}	
	adrl 		r5,CHEAT
	adrl		r6,Cheat_count
	ldr			r2,[r6]
cheat_loop:
	cmp			r2,#0
	beq			cheat_loop_end	
	ldmia   r5!,{r3-r4}
	strb		r4,[r3]
	sub 		r2,#0x01
	b				cheat_loop
cheat_loop_end:
	ldmfd   SP!, {r4-r6}
nocheat:
	ldr		r2,RTS_resume
	cmp		r2,#0
	bne		resume_wait
resume_no:
	ldr 		pc,[r0,#-(0x04000000-0x03FFFFF4)] @;to normal IRQ routine									
@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
@; Resume (SELECT in the browser): the kernel sets RTS_resume. The game starts as
@; always, until its sound timer runs (a state can't hold how that is set) or 5
@; seconds at most; then the state loads, and call_Load notes at 0x3007FE4 that
@; it has. Nothing is written to SRAM: a write there makes the cart copy the state
@; to the SD card again, and reading it meanwhile damaged both.
resume_wait:
	ldr		r1,[r0,#-0x1C]		@; frames so far, at 0x3007FE4; below 0: done
	adds	r1,r1,#1
	bmi		resume_no
	str		r1,[r0,#-0x1C]
	cmp		r1,#30
	blt		resume_no
	add		r12,r0,#0x100
	ldrh	r2,[r12,#2]			@; timers 0 and 1
	ldrh	r3,[r12,#6]
	orr		r2,r2,r3
	tst		r2,#0x80
	cmpeq	r1,#0x130
	blt		resume_no
	b		call_Load
RTS_resume:
	.word 0
reset_now:
	adr r1,reset_code
	adr r3,reset_end
	mov r2,#0x02000000
copy_loop:
	ldr r0,[r1],#4
	str r0,[r2],#4
	cmp r1,r3
	blt copy_loop
	mov r0,#0x02000000
	add r0,r0,#1
	bx r0
@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
RTS_Sleep_key:
	.word 0xFB @;L+R+select
RTS_Reset_key:
	.word 0xF7 @;L+R+Start
@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
	.align	
	.thumb
reset_code:
	ldr r0,quit_mark	@; Quit to menu, not switching on: the kernel reads this
	ldr r1,quit_mark+4	@; (work RAM the reset keeps; see QUIT_MARK in ezkernel.h)
	str r0,[r1]
	mov r0,#0x20
	lsl r3,r0,#22 @;#0x8000000 r3
	lsl r0,r0,#12 @;#0x0020000
	add r4,r3,r0  @;#0x8020000 r4
	add r5,r4,r0  @;#0x8040000 r5
	lsl r1,r0,#8  @;#0x2000000
	add r2,r3,r1  @;#0xa000000
	lsr r1,r3,#4  @;#0x0800000
	sub r6,r2,r1  @;#0x9800000
	lsr r1,r1,#4  @;#0x0080000
	add r6,r6,r1  @;#0x9880000 r6
	sub r2,r2,r0  @;#0x9fe0000 r2
	sub r7,r2,r0  @;#0x9fc0000 r7

	mov r0,#210
	lsl r0,r0,#8  @;0xd200 r0
	mov r1,#21
	lsl r1,r1,#8  @;0x1500 r1

	strh r0,[r2]
	strh r1,[r3]
	strh r0,[r4]
	strh r1,[r5]

	lsr r0,r3,#12 @;#0x0008000 r0
	add r0,#2 		@;#0x0008002 r0

	strh r0,[r6]
	strh r1,[r7]

	lsl r1,r0,#11 @;#0x4000000
	sub r1,r1,#8  @;#0x3FFFFFA
	mov r0,#0xfc  @;#252 r0
	str r0,[r1]   @;#0x3FFFFFA (mirror of #0x3007FFA
	swi 0x01
	swi 0x00
	.align 2
quit_mark:
	.word 0x74697551, 0x03007000	@; "Quit"
reset_end:
@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
	.arm
sleep_now:
	stmfd sp!,{r4-r11,lr}
	add r1,r0,#REG_SOUND1CNT_L
	@;copy and push 32 bytes
	ldmia r1!,{r2-r9}
	stmfd sp!,{r2-r9}
	@;copy and push 32 bytes
	ldmia r1!,{r2-r9}
	stmfd sp!,{r2-r9}
	@;r3 = contents of REG_SOUND3CNT_X

	@;save old io values
	add r1,r0,#REG_IE
	ldrh r4,[r1]
	ldr r5,[r0,#REG_P1]
	ldrh r6,[r0,#REG_DISPCNT]

	@;enable ints on Keypad, Game Pak
	ldr r1,=0xFFFF1000
	str r1,[r0,#REG_IE]
	mov r1,#0xC0000000		@;interrupt on start+sel
	@;orr r1,r1,#0x000C0000
	ldr		r2,RTS_Wakeup_key
	MVN R2,R2
	lsl	r2,r2,#0x10
	orr r1,r1,r2
	str r1,[r0,#REG_P1]
	strh r0,[r0,#REG_SOUNDCNT_X]	@;sound off
	orr r1,r6,#0x80
	strh r1,[r0,#REG_DISPCNT]			@;LCD off

	swi 0x030000

	@;Loop to wait for letting go of Sel+start
loop:
	mov r0,#REG_BASE
	ldr r1,[r0,#REG_P1]
	ldr		r7,RTS_Wakeup_key
	and r1,r1,r7
	@;cmp r1,#0x000C
	cmp r1,r7
	bne loop

	@;spin until VCOUNT==159, then 160, three times
	mov		r2,#3
spin2:
	ldrh r1,[r0,#REG_VCOUNT]
	cmp r1,#159
	bne spin2
spin4:
	ldrh r1,[r0,#REG_VCOUNT]
	cmp r1,#160
	bne spin4
	subs	r2,r2,#1
	bne		spin2

	@;restore interrupts
	add r1,r0,#REG_IE
	strh r4,[r1]
	@;restore joystick interrupt
	str r5,[r0,#REG_P1]
	mov r4,#0x1000 @;clear the damn joystick interrupt
	strh r4,[r1,#2]

	@;restore screen
	strh r6,[r0,#REG_DISPCNT]
	ldmfd sp!,{r2-r9}
	@;restore sound state
	str r3,[r0,#REG_SOUNDCNT_X]
	add r1,r0,#0x80
	stmia r1!,{r2-r9}
	add r1,r0,#0x60
	ldmfd sp!,{r2-r9}
	stmia r1!,{r2-r9}
	ldmfd sp!,{r4-r11,lr}
	@;spin until VCOUNT==160, triggers next vblank
spin3:
	ldrh r1,[r0,#REG_VCOUNT]
	cmp r1,#160
	bne spin3  @<insert ytmnd cliche here>
	@;all done!
	ldr pc,[r0,#-(0x04000000-0x03FFFFF4)] @to IRQ routine
	@b b_pressed_quit
	.align
RTS_Wakeup_key:
	.word 0x3F3 @;start and select
@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
@;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
	.arm
@;------------------------------------------------------
@;------------------------------------------------------
clean_screen:
	mov		r2,#0x6000000
	add		r3,r2,#0x12C00
	mov		r0,#0
clearLCD:
	str		r0,[r2],#+4
	cmp		r2,r3
	blt		clearLCD
	
	bx		lr		
@;------------------------------------------------------
SetRampage:
	ldr 	r1,=0xD200
	ldr 	r2,=0x1500
	ldr 	r3,=0x9fe0000
	strh 	r1,[r3]
	mov 	r3,#0x8000000
	strh  r2,[r3]
	add 	r3,r3,#0x20000
	strh 	r1,[r3]
	add 	r3,r3,#0x20000
	strh  r2,[r3]
	ldr 	r3,=0x9C00000
	strh  r0,[r3]
	ldr 	r3,=0x9FC0000
	strh  r2,[r3]
	bx		lr
@;------------------------------------------------------
@;------------------------------------------------------
@;WriteSram_val:        @; sram address, val
@;	STRB    R1, [R0],#1
@;	LSR     R1, R1, #0x8
@;	STRB    R1, [R0],#1
@;	LSR     R1, R1, #0x8
@;	STRB    R1, [R0],#1
@;	LSR     R1, R1, #0x8
@;	STRB    R1, [R0]
@;	BX      LR
@;------------------------------------------------------
WriteSram: @;(u32 address, u8 *data, u32 size)
	add		r2,r2,r0
1:	ldrh	r3,[r1],#2
	strb	r3,[r0],#1
	mov		r3,r3,lsr #8
	strb	r3,[r0],#1
	cmp		r0,r2
	bne		1b
	bx		lr
@;------------------------------------------------------
ReadSram: @;(u32 address, u8 *data, u32 size)
	add		r2,r2,r0
1:	ldrb	r3,[r0],#1
	ldrb	r4,[r0],#1
	orr		r3,r3,r4,lsl #8
	strh	r3,[r1],#2			@; VRAM takes no single bytes
	cmp		r0,r2
	bne		1b
	bx		lr
@;------------------------------------------------------
@; Copies r8 entries of state_pages from r7 on with r6, WriteSram or ReadSram.
@; Without the stack, which is being overwritten when loading. Uses r0-r5, r9.
igm_pages:
	mov		r9,lr
1:	ldrb	r0,[r7,#6]
	bl		SetRampage
	ldr		r1,[r7],#4
	ldrh	r0,[r7],#3
	ldrb	r2,[r7],#1
	add		r0,r0,#0x0E000000
	mov		r2,r2,lsl #10
	mov		lr,pc
	bx		r6
	subs	r8,r8,#1
	bne		1b
	bx		r9
@;------------------------------------------------------
backup_LCD:
	stmfd	sp!,{r0-r9,lr}
	adrl	r6,WriteSram
	b		1f
restore_LCD:			@; r6: the game DISPCNT, set once VRAM is back
	stmfd	sp!,{r0-r9,lr}
	mov		r3,#0x4000000
	bic		r1,r6,#0x1F00		@; meanwhile its mode, layers off: only its backdrop
	strh	r1,[r3]
	adrl	r6,ReadSram
1:	adrl	r7,lcd_pages
	mov		r8,#2
	bl		igm_pages
	ldmfd	sp!,{r0-r9,pc}
@;------------------------------------------------------
@;------------------------------------------------------
restore2_IO:        @; IOaddress, offset
	ldrb	r3,[r1]
	ldrb	r4,[r1,#1]
	orr		r3,r3,r4,lsl #8
	strh	r3,[r0]
	bx lr
@;restore4_IO:        @; IOaddress, offset
@;	LDRB    R3, [R1]
@;	LSL 		R4,R3,#0
@;	LDRB    R3, [R1,#1]
@;	LSL 		R5,R3,#8
@;	ORR			R4,R5	
@;	LDRB    R3, [R1,#2]
@;	LSL 		R5,R3,#16
@;	ORR			R4,R5
@;	LDRB    R3, [R1,#3]
@;	LSL 		R5,R3,#24
@;	ORR			R4,R5
@;	STR     R4, [R0]
@;	bx lr
@;------------------------------------------------------
@;------------------------------------------------------
ingamemenu_now:
	stmfd	sp!,{r0-r12,lr}
	
	mov 	r7,#0x4000000
	add 	r1,r7,#REG_SOUND1CNT_L
	ldr		r11,spend_0x80
	add		r11,#0x40     @;0x3007EC0
  
	add   r3,r11,#0x32 	@; IO 0x60-0x90 offset 0x100-130
loopbak:
	ldrh  r2,[r1],#2
	strh  r2,[r11],#2
	cmp   r11,r3
	bne   loopbak	
	
	ldrh r2,[r7,#0xBA]@;DMA0CNT_H	
	strh  r2,[r11],#2 @;offset 0x72
	ldrh r2,[r7,#0xC6]@;DMA1CNT_H	
	strh  r2,[r11],#2 @;offset 0x74	
	ldrh r2,[r7,#0xD2]@;DMA2CNT_H	
	strh  r2,[r11],#2 @;offset 0x76
	ldrh r2,[r7,#0xDE]@;DMA3CNT_H	
	strh  r2,[r11],#2 @;offset 0x78	
		
	ldrh 	r3,[r7,#REG_SOUNDCNT_L]  @;san guo
	stmfd	sp!,{r3}		
	ldrh 	r3,[r7,#REG_SOUNDCNT_X]  @;bak
	stmfd	sp!,{r3}		
	
	ldrh  r6,[r7]     @;Displaly Control
	ldrh	r1,[r7,#0x50]		@; and BLDCNT, in its top half
	orr		r6,r6,r1,lsl #16
	stmfd	sp!,{r6}
	
	mov 	r3,#0x0	
	strh 	r3,[r7,#0x54]	@;Bldy Brightness

	strh 	r3,[r7,#0xBA]	@;DMA0CNT_H	0086game
	strh 	r3,[r7,#0xC6]	@;DMA1CNT_H		
	strh 	r3,[r7,#0xD2]	@;DMA2CNT_H	
	strh 	r3,[r7,#0xDE]	@;DMA3CNT_H	
	@;mov 	r2,#0	
	strh 	r3,[r7,#208]  @;IME =0 Disable

	strh 	r3,[r7,#REG_SOUNDCNT_X] @;sound off

@; the game stays on screen while it is kept in SRAM; the stock menu switched
@; to mode 3 first, which showed the game graphics as noise meanwhile
	mov		r0,#0				@; the game fades out
	mov		r1,#2
	bl		igm_fade
	bl 		backup_LCD
	bic		r6,r6,#0x1F00		@; its layers off while VRAM is cleared
	strh	r6,[r7]
	bl		igm_mode3
@; start: the menu, a list after the Setup screen of Ukur, drawn again on each press
	mov		r11,#0				@; the row the square is on: Return to game
	mov		r10,#0				@; nothing saved yet (igm_status)
igm_show:						@; from a dark screen with its layers off
	bl		igm_draw
	ldr  	r6,=0x403 		@;MODE_3 | BG2_ENABLE
	strh 	r6,[r7]	
	mov		r0,#16				@; the menu fades in
	mvn		r1,#1
	bl		igm_fade
	b		waitSeletc
begin_show:
	bl		igm_draw
waitSeletc:						@; a frame at a time, for the counter
	bl		igm_tick
	bl		igm_keys
	beq		waitSeletc
	mov		r8,r0
pressdown:						@; until it is let go
	bl		igm_tick
	bl		igm_keys
	bne		pressdown

	bl		igm_count			@; r0: rows
	cmp		r8,#0x40			@;up
	bne		1f
	subs	r11,r11,#1
	addlt	r11,r11,r0			@; round to the last
	b		begin_show
1:	cmp		r8,#0x80			@;down
	bne		2f
	add		r11,r11,#1
	cmp		r11,r0
	movge	r11,#0				@; round to the first
	b		begin_show
2:	cmp		r10,#1				@; anything else uses SRAM, also going back to the game:
	ble		3f					@; not while the cart copies from it
	bl		igm_tick
	b		2b
3:	cmp		r8,#1				@;A
	beq		A_pressed
	cmp		r8,#2				@;B 
	beq		b_pressed_quit
	b		waitSeletc
A_pressed:						@; rows: Return to game, Save and continue, Save and
	cmp		r11,#1				@; quit, Load state, Quit to menu, Cheats
	blt		b_pressed_quit		@; Return to game
	cmp		r11,#4
	beq		reset_now
	cmp		r11,#5
	beq		call_Cheat
	ldr		r0,RTS_switch	@; Save state is off: none of these does anything
	cmp		r0,#1
	bne		waitSeletc
	cmp		r11,#3
	beq		call_Load
	b		call_Save			@; and once it is on the card, igm_tick goes on
	@;-------------------------------------
@;ingamemenu_exit:
b_pressed_quit:	
	ldmfd	sp!,{r6}
	mov		r0,#0				@; the menu fades out
	mov		r1,#2
	bl		igm_fade
	bl 		restore_LCD
	strh	r6,[r7]				@; Displaly Control
	mov		r0,#16				@; the game fades in
	mvn		r1,#1
	bl		igm_fade
	mov		r1,r6,lsr #16		@; its own BLDCNT
	strh	r1,[r7,#0x50]
save_exit:
		
	mov 	r2,#1
	strh 	r2,[r7,#208]
	
	ldmfd	sp!,{r3}
	strh 	r3,[r7,#REG_SOUNDCNT_X]
	
	ldmfd	sp!,{r3}	
	strh 	r3,[r7,#REG_SOUNDCNT_L]  @;san guo
	
	ldr		r11,spend_0x80
	add		r0,r11,#0x40 @;0x3007EC0
	
	ldrh  r3,[r0],#2
	strh 	r3,[r7,#0x60]	@;SOUND1CNT_L
	ldrh  r3,[r0],#6
	strh 	r3,[r7,#0x62]	@;SOUND1CNT_H
	ldrh  r3,[r0],#8
	strh 	r3,[r7,#0x68]	@;SOUND2CNT_L
	ldrh  r3,[r0],#8
	strh 	r3,[r7,#0x70]	@;SOUND3CNT_L
	ldrh  r3,[r0],#8
	strh 	r3,[r7,#0x78]	@;SOUND3CNT_L
	
	add		r11,#0x70   @;0x3007EC0+0x30
	add 	r11,#2
	ldrh  r3,[r11],#2
	strh 	r3,[r7,#0xBA]	@;DMA0CNT_H
	ldrh  r3,[r11],#2
	strh 	r3,[r7,#0xC6]	@;DMA1CNT_H	
	ldrh  r3,[r11],#2	
	strh 	r3,[r7,#0xD2]	@;DMA2CNT_H	
	ldrh  r3,[r11],#2
	strh 	r3,[r7,#0xDE]	@;DMA3CNT_H	
		
	mov 	r0,#0x00
	bl 		SetRampage		
	
	ldmfd	sp!,{r0-r12,PC}
	@;===================================================	
call_Save:						@; and back to the menu, which then says Saved
	mov		r10,#0x8000			@; Saving, no number yet
	bl		igm_draw
	
	adrl	r6,WriteSram		@; work RAM and palettes
	adrl	r7,state_pages
	mov		r8,#6
	bl		igm_pages

	@; its picture has to be back in VRAM for this: the screen goes dark meanwhile
	mov		r0,#0
	mov		r1,#2
	bl		igm_fade
	mov		r7,#0x4000000
	ldr		r6,[sp]				@; the Displaly Control of the game, and BLDCNT
	bl 		restore_LCD
	bic		r1,r6,#0x1F00		@; layers off: see-through sprites ignore the dark
	strh	r1,[r7]
		
	adrl	r6,WriteSram		@; VRAM and OAM
	adrl	r7,state_pages+6*8
	mov		r8,#3
	bl		igm_pages

	@;R4-R11
	mrs	  r0,CPSR    @;Back up
	ldr		r7,spend_0x80
	add		r7,#0x30  @;{r4-r11,sp,lr} SPSR  0x28+4
		
	mov		r1, #0xDF		@; Switch to systme Mode
	msr		cpsr_cf, r1
	NOP
	mov		r6,sp
	stmia r7!,{r6,lr}	
	mov		r1,#0xD3			@; and the stack of the BIOS: a game mostly waits for the next
	msr		cpsr_cf,r1			@; frame in there, and goes on with what is on it
	NOP
	str		sp,[r7,#-0xC]		@; offset 0x2C
	
	msr 	cpsr_cf,r0	;@return IRQ mode	
	NOP
	
	ldr 	r0,=0x0E008400
	ldr		r1,spend_0x80
	mov 	r2,#0x80
	bl 		WriteSram	
	
	@;04000000-040003FE   I/O Registers
	ldr r0,=0x0E009000
	mov r1,#0x4000000
	mov r2,#0x60					@;0x0-0x60
	bl 	WriteSram
	ldr		r6,[sp]				@; two of these the menu has changed: the own of the game
	mov		r1,r6,lsr #8		@; (layers: the top half of Displaly Control)
	strb	r1,[r0,#-0x5F]
	mov		r1,r6,lsr #16		@; BLDCNT
	strb	r1,[r0,#-0x10]
	mov		r1,r6,lsr #24
	strb	r1,[r0,#-0xF]
	
	ldr 	r0,=0x0E009060
	ldr		r1,spend_0x80
	add 	r1,#0x40	
	@;ldr 	r1,=0x2010000
	mov 	r2,#0x30   				@;0x60-0x90
	bl 		WriteSram		
	
	ldr r0,=0x0E009090
	mov r1,#0x4000000
	add r1,#0x90          @;0x90-0x3FE
	mov r2,#0x370
	bl 	WriteSram
	
	@;FLAG	
	ldr r0,=0x0E00FFF0
	adrl r1,S_RTS_FLAG
	mov r2,#0x10
	bl 	WriteSram	
		
	mov		r7,#0x4000000		@; the copy of the picture is still kept: to the menu again
	ldr		r10,=(10<<8|60)		@; 10 seconds for the cart to copy it to the card
	b		igm_show
	@;===================================================		
	@;===================================================	
call_Load:						@; in the dark: the game writes over the menu in VRAM
	mov		r7,#0x4000000		@; silence first: coming from resume_wait the game still
	mov		r0,#0				@; plays, and its sound DMAs would run on into what is written
	strh	r0,[r7,#0xC6]		@;DMA1CNT_H
	strh	r0,[r7,#0xD2]		@;DMA2CNT_H
	strh	r0,[r7,#REG_SOUNDCNT_X]
	mov		r1,#2				@; the menu fades out
	bl		igm_fade
	mov		r1,#3				@; layers off
	strh	r1,[r7]
	bl		igm_mode3			@; Loading, in the middle, as when the kernel starts a game
	bl		clean_screen
	adrl	r0,w_loading
	mov		r1,#((240-w_loading_w)/2)
	mov		r2,#(84-IGM_BASE)
	adrl	r3,c_ink
	bl		igm_word
	bl		igm_frame			@; from the top of a frame
	ldr		r6,=0x403
	strh	r6,[r7]
	mov		r0,#0
	strh	r0,[r7,#0x54]		@; light

	mov		r10,#0x4000000
	adrl	r6,ReadSram			@; work RAM: no stack from here on
	adrl	r7,state_pages
	mov		r8,#5
	bl		igm_pages
	mov		r1,#16				@; dark again while the rest goes over the screen
	strh	r1,[r10,#0x54]
	mov		r1,#3
	strh	r1,[r10]
	mov		r8,#4				@; palettes, VRAM and OAM
	bl		igm_pages

	@;-------------------------------------
	LDR r11,=0x0E009000
	ldrb	r8,[r11]			@; Displaly Control, for the end
	ldrb	r1,[r11,#1]
	orr		r8,r8,r1,lsl #8
	
	adrl r9,register_list
register_list_loop:
	ldrh r2,[r9],#2
	cmp r2 ,#0xFF00
	beq register_list_end
	add r0,r10,r2   @;0x4000000  0x4000002 0x4000004
	add r1,r11,r2
	bl  restore2_IO
	b 	register_list_loop
register_list_end:

	ldr 	r0,=0x0E008400
	ldr		r1,spend_0x80	@;temp buff
	mov 	r2,#0x80
	bl 		ReadSram	
	
	mrs	  r0,CPSR
	ldr		r7,spend_0x80
	add		r7,#0x28      @;SPSR offset
	
	ldmia	r7!,{r2}			@;r7=0x2C
	msr		SPSR_cxsf,r2	@;restore SPSR_irq  

	ldr		r3,[r7]				@; the stack of the BIOS, 0x2C: loading while the game was
	mov		r1,#0xD3			@; not waiting restarted it. Older states have no such value
	msr		cpsr_cf,r1			@; there: only one near where it is now
	NOP
	eor		r2,r3,sp
	cmp		r2,#0x100
	movlo	sp,r3
	mov		r1, #0xDF		  @;Switch to systme Mode
	msr		cpsr_cf, r1
	NOP
	add		r7,#0x4					@;offset 0x30
	ldmia r7!,{r13-r14}

	msr 	cpsr_cf,r0	  @;restore IRQ	
	NOP

	@;spin until VCOUNT==160, triggers next vblank
	mov 	r0,#0x4000000 
spin3_load:
	ldrh 	r1,[r0,#REG_VCOUNT]
	cmp 	r1,#160
	bne 	spin3_load  
	@; only now its picture: where the layers stand can't be read back, so no state has
	@; it, and the VBlank handler of the game sets it next. Shown earlier, they stood wrong.
	add		r0,r10,#0x50
	add		r1,r11,#0x50
	bl		restore2_IO			@; BLDCNT
	mov		r0,#0
	strh	r0,[r10,#0x54]		@; BLDY: light
	bl		SetRampage
	mov		r0,r10
	strh	r8,[r0]				@; Displaly Control
	ldr		r12,spend_0x80
	ldrh	r1,[r0,#0x82]		@; sound again: both FIFOs emptied, then the DMAs as the
	orr		r1,r1,#0x8800		@; state had them (ingamemenu_now kept them at 0x72), just
	strh	r1,[r0,#0x82]		@; before the VBlank handler of the game goes on
	ldrh	r1,[r12,#0x74]
	strh	r1,[r0,#0xC6]
	ldrh	r1,[r12,#0x76]
	strh	r1,[r0,#0xD2]
	ldmia r12!,{r4-r11,sp,lr}
	mov		r1,#0x80000000		@; loaded: resume_wait is done
	str		r1,[r0,#-0x1C]
	
	ldr 	pc,[r0,#-(0x04000000-0x03FFFFF4)] @;to normal IRQ routine		

	@;===================================================	
	@;===================================================		
call_Cheat:						@; switch them the other way, and stay in the menu
	ldr		r2,CheatONOFF
	ldr		r3,[r2]
	subs	r3,r3,#1
	movne	r3,#1
	str		r3,[r2]
	b		begin_show

	@;--------------
CheatONOFF:	
	.word	 0x03007FE0
	@;===================================================	
@;===================================================
@; The drawing of the menu: words prerendered in Geist Pixel
@; (ingame_menu_art.inc) on black, in the kernel launcher's layout: a small
@; grey title, the names from x 28, a tick scale at x 8 (a tick per row, a
@; short one between), and on the chosen row an 8 px white line on the scale
@; and Ukur's violet square.
IGM_BASE	= 13		@; rows of a word above its baseline (tools/make-ingame-art.py)
IGM_TITLE	= 18		@; baseline of PAUSED: its capitals from y 8
IGM_ROW0	= 32		@; top of the first row (a row: 16 px, names on baseline 13)
IGM_ROW		= 22		@; six rows fit: the last one's capitals end at y 154
IGM_TICK	= 0x35AD	@; #6A6A6A, a row's tick
IGM_TICK2	= 0x1CE7	@; #3C3C3C, the ticks between
IGM_BLUE	= 0x7DEF	@; #7C7CFF, the square of Ukur
	.arm
	.align 2
@; Darkens the screen BLDY = r0, then r0 + r1 a frame on, while within 0..16
@; (brightness down on every layer and the backdrop). Uses r0-r3, r12.
igm_fade:
	mov		r12,lr
	mov		r3,#0x4000000
	mov		r2,#0xFF
	strh	r2,[r3,#0x50]
1:	strh	r0,[r3,#0x54]
	bl		igm_frame
	add		r0,r0,r1
	cmp		r0,#16
	bls		1b
	bx		r12

@; to the start of the next VBlank. Uses r2, r3.
igm_frame:
	mov		r3,#0x4000000
2:	ldrh	r2,[r3,#6]
	cmp		r2,#160
	beq		2b
3:	ldrh	r2,[r3,#6]
	cmp		r2,#160
	bne		3b
	bx		lr

@; BG2 where mode 3 wants it. r7: 0x4000000. Uses r3.
igm_mode3:
	mov 	r3,#0x0100
	strh 	r3,[r7,#0x20]	@;Rotation/Scaling BG2P
	strh 	r3,[r7,#0x26]
	mov 	r3,#0x0
	strh 	r3,[r7,#0x22]
	strh 	r3,[r7,#0x24]
	str 	r3,[r7,#0x28]	@;BG2X/Y
	str 	r3,[r7,#0x2c]
	bx		lr

@; r0 = rows: Return to game, Save and continue, Save and quit, Load state,
@; Quit to menu, and Cheats when the game has any
igm_count:
	ldr		r0,Cheat_count
	cmp		r0,#0
	movne	r0,#6
	moveq	r0,#5
	bx		lr

@; fills r2 x r3 pixels at r0, r1 with r12
igm_fill:
	stmfd	sp!,{r4-r6,lr}
	mov		r4,#0x6000000
	mov		r5,#480
	mla		r4,r1,r5,r4
	add		r4,r4,r0,lsl #1
1:	mov		r6,r2,lsl #1
2:	subs	r6,r6,#2
	strh	r12,[r4,r6]
	bne		2b
	add		r4,r4,#480
	subs	r3,r3,#1
	bne		1b
	ldmfd	sp!,{r4-r6,pc}

@; draws word r0 with its left edge at r1, its top row at r2, shades from table r3
igm_word:
	stmfd	sp!,{r4-r11,lr}
	add		r11,r0,#2			@; past its width
1:	ldrb	r4,[r11],#1			@; x of the letter in the word
	cmp		r4,#255
	ldmeqfd	sp!,{r4-r11,pc}
	ldrb	r5,[r11],#1			@; the letter
	adrl	r6,igm_letter_at
	mov		r5,r5,lsl #1
	ldrh	r5,[r6,r5]
	adrl	r0,igm_letters
	add		r0,r0,r5
	ldrb	r4,[r0],#1			@; w
	ldrb	r5,[r0],#1			@; h
	ldrsb	r6,[r0],#1			@; dx
	ldrsb	r7,[r0],#1			@; dy
	ldrb	r8,[r11,#-2]
	add		r6,r6,r8
	add		r6,r6,r1			@; left edge on screen
	add		r7,r7,r2			@; top row on screen
	mov		r8,#480
	mul		r7,r8,r7			@; first pixel: y*480 + x*2 bytes into VRAM
	add		r7,r7,r6,lsl #1
	add		r7,r7,#0x6000000
	add		r10,r4,#3
	mov		r10,r10,lsr #2		@; bytes a row: 4 pixels a byte
2:	mov		r8,#0
3:	ldrb	r9,[r0,r8,lsr #2]
	and		r12,r8,#3
	mov		r12,r12,lsl #1
	mov		r9,r9,lsr r12
	ands	r9,r9,#3
	movne	r9,r9,lsl #1
	ldrneh	r9,[r3,r9]
	addne	r12,r7,r8,lsl #1
	strneh	r9,[r12]
	add		r8,r8,#1
	cmp		r8,r4
	blt		3b
	add		r0,r0,r10
	add		r7,r7,#480
	subs	r5,r5,#1
	bne		2b
	b		1b

@; the whole menu, with the square on row r11
igm_draw:
	stmfd	sp!,{r4-r7,lr}
	bl		clean_screen
	adrl	r0,w_paused			@; the title, small and grey, over the names
	mov		r1,#28
	mov		r2,#(IGM_TITLE-IGM_BASE)
	adrl	r3,c_mute
	bl		igm_word
	bl		igm_count
	mov		r7,r0
	mov		r4,#0				@; row
	mov		r5,#IGM_ROW0		@; its top
4:	adrl	r6,igm_names
	ldr		r0,[r6,r4,lsl #2]
	add		r0,r6,r0
	mov		r1,#28
	add		r2,r5,#(13-IGM_BASE)
	adrl	r3,c_mute
	cmp		r4,r11
	subeq	r3,r3,#8			@; c_ink: just before c_mute
	bl		igm_word
	mov		r0,#8				@; its tick, or on the chosen row the line
	add		r1,r5,#8
	mov		r3,#1
	cmp		r4,r11
	moveq	r2,#8
	ldreq	r12,=0x7FFF
	movne	r2,#4
	ldrne	r12,=IGM_TICK
	bl		igm_fill
	sub		r0,r7,#1			@; the short tick under it, but the last row
	cmp		r4,r0
	beq		6f
	mov		r0,#8
	add		r1,r5,#(8+IGM_ROW/2)	@; half way to the next
	mov		r2,#2
	mov		r3,#1
	ldr		r12,=IGM_TICK2
	bl		igm_fill
6:	cmp		r4,r11				@; the square, between the line and the name
	bne		5f
	mov		r0,#20
	add		r1,r5,#6
	mov		r2,#5
	mov		r3,#5
	ldr		r12,=IGM_BLUE
	bl		igm_fill
5:	bl		igm_save_row		@; Saving, or Off, on the save row
	cmp		r4,r0
	bleq	igm_status
	cmp		r4,#5				@; on the right of Cheats: On, Off
	bne		10f
	ldr		r0,CheatONOFF
	ldr		r0,[r0]
	cmp		r0,#1
	bl		igm_on_off
10:	add		r4,r4,#1
	add		r5,r5,#IGM_ROW
	cmp		r4,r7
	blt		4b
	ldmfd	sp!,{r4-r7,pc}
@; On (eq) or Off (ne), on the right of the row at r5
igm_on_off:
	adrl	r0,w_on
	adrl	r3,c_ink
	beq		igm_right
	adrl	r0,w_off
	adrl	r3,c_mute
igm_right:						@; word r0, shades r3
	ldrh	r1,[r0]
	rsb		r1,r1,#232
igm_right_at:
	add		r2,r5,#(13-IGM_BASE)
	b		igm_word

@; On the right of Save state (r5: its top): Off, or by r10 nothing (0), Saved
@; (1) or the seconds still to wait while saving (seconds << 8 | frames).
igm_status:						@; few registers: below 0x3007EFC are the sound DMAs
	stmfd	sp!,{r6,lr}
	ldr		r0,RTS_switch
	cmp		r0,#1
	blne	igm_on_off
	movs	r6,r10,lsr #8		@; the seconds
	adrl	r0,w_saved
	adrl	r3,c_ink
	bne		1f
	cmp		r10,#1
	bleq	igm_right
	ldmfd	sp!,{r6,pc}
1:	cmp		r6,#10				@; Saving: the seconds alone, the name is long; right to
	mov		r1,#226				@; left: 10 is a 0 and a 1, before the count (0x80) "--"
	movgt	r0,#10
	moveq	r0,#0
	movlt	r0,r6
	bl		igm_digit
	cmp		r6,#10
	mov		r1,#218
	moveq	r0,#1
	movgt	r0,#10
	blge	igm_digit
	ldmfd	sp!,{r6,pc}

@; digit r0 at x r1 in the row at r5: 3 x 5 squares of 2 pixels
igm_digit:
	stmfd	sp!,{r4-r8,lr}
	adrl	r4,igm_digits
	mov		r0,r0,lsl #1
	ldrh	r4,[r4,r0]
	mov		r7,r1
	add		r6,r5,#2			@; y: as tall as the capitals
1:	mov		r8,#0
2:	movs	r4,r4,lsr #1
	add		r0,r7,r8
	mov		r1,r6
	mov		r2,#2
	mov		r3,#2
	ldr		r12,=0x7FFF			@; c_ink
	blcs	igm_fill
	add		r8,r8,#2
	cmp		r8,#6
	bne		2b
	add		r6,r6,#2
	cmp		r4,#0
	bne		1b
	ldmfd	sp!,{r4-r8,pc}

@; the keys held, as r0: 0 (eq) for none. Uses r1.
igm_keys:
	mov		r1,#0x4000000
	ldr		r0,[r1,#0x130]
	mvn		r0,r0
	movs	r0,r0,lsl #22
	mov		r0,r0,lsr #22
	bx		lr

@; a frame on, and the counter in r10 with it
igm_tick:
	stmfd	sp!,{r5,lr}
	bl		igm_frame
	cmp		r10,#0x100
	blt		1f
	sub		r10,r10,#1
	tst		r10,#0xFF
	bne		1f
	subs	r10,r10,#(0x100-60)	@; a second less
	cmp		r10,#0x100
	movlt	r10,#1				@; it is on the card: Saved
	bl		igm_save_row
	mov		r5,#IGM_ROW
	mov		r1,#IGM_ROW0
	mla		r5,r0,r5,r1
	mov		r0,#184			@; right of the longest name (ends at x 172)
	add		r1,r5,#1
	mov		r2,#48
	mov		r3,#16
	mov		r12,#0
	bl		igm_fill
	bl		igm_status
	cmp		r10,#1				@; on the card now, the square still on that row:
	bne		1f					@; back to the game, or quit
	cmp		r11,#2
	bgt		1f
	cmp		r11,#1
	blt		1f
	ldmfd	sp!,{r5,lr}			@; leaves the flags
	beq		b_pressed_quit
	b		reset_now
1:	ldmfd	sp!,{r5,pc}

@; r0: the row that shows Saving: Save and quit when the square is on it,
@; else Save and continue
igm_save_row:
	cmp		r11,#2
	moveq	r0,#2
	movne	r0,#1
	bx		lr
	.ltorg
igm_digits:						@; rows of 3 squares, lowest bit first
	.hword	0x7B6F,0x7493,0x73E7,0x79E7,0x49ED,0x79CF,0x7BCF,0x4927,0x7BEF,0x79EF,0x01C0	@; and a dash
	.align 2
igm_names:
	.word	w_return-igm_names, w_save-igm_names, w_savequit-igm_names, w_load-igm_names, w_quit-igm_names, w_cheats-igm_names
	.align
	.align
@; what a state holds: where it is, where in the page, the page, KB
lcd_pages:						@; the part of VRAM the menu draws over
	.word	0x6000000
	.hword	0
	.byte	0x20,64
	.word	0x6010000
	.hword	0
	.byte	0x30,11
state_pages:
	.irp	n,0,1,2,3
	.word	0x2000000+\n*0x10000
	.hword	0
	.byte	0x40+\n*0x10,64
	.endr
	.word	0x3000000
	.hword	0
	.byte	0x80,32
	.word	0x5000000
	.hword	0x8000
	.byte	0x80,1
	.word	0x6000000
	.hword	0
	.byte	0x90,64
	.word	0x6010000
	.hword	0
	.byte	0xA0,32
	.word	0x7000000
	.hword	0x8000
	.byte	0xA0,1
register_list:
	.hword 0x0002,0x0004,0x0008,0x000A,0x000C,0x000E,0x0048
	.hword 0x004A,0x0052
	.hword 0x0084
	.hword 0x0060,0x0062,0x0068,0x0070,0x0072,0x0078
	.hword 0x0080,0x0082,0x0088                 @;0x008C,0x008E,
	.hword 0x0090,0x0092,0x0094,0x0096,0x0098,0x009A,0x009C,0x009E
	
	.hword 0x00B8,0x00C4,0x00D0,0x00DC  @;DMA
	.hword 0x0120,0x0122,0x0124,0x0126,0x0128,0x012A,0x012C,0x0132,0x0134
	.hword 0x0140,0x0150,0x0154,0x0200,0x0204,0x0208,0xFF00
	.align
@;------------------------------------------------	
#include "ingame_menu_art.inc"
	.align
S_RTS_FLAG:
 	.byte  'E','Z','-','O','m','e','g','a','R','T','C','F','I','L','E','.'
	.align	
	.align	
RTS_switch: 
	.word 0x00000000
Cheat_count:
	.word 0x00000000	
no_CHEAT_end:
CHEAT:
	.space 0x400
	.align
RTS_ReplaceIRQ_end:
@; tools/build.sh checks that RTS_ReplaceIRQ_start..no_CHEAT_end stays within
@; the 0x1000 bytes GBApatch.c keeps for it (PATCH_LENGTH).
   .end
