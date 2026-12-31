; bank_ctf.asm
; CTF flag function + trigger check
; Condition: 80 coins, on Yoshi's Island 2, at the moment of acquiring Fire Flower
;
; Called via JSL from inside GiveMarioFire (bank_01.asm), right after
; "Powerup" ($19) is set to 3. Since GiveMarioFire is only ever reached
; when the game has already determined the item granted is specifically
; fire flower, no powerup-type check is needed here - this hook site
; guarantees that condition on its own.

org $108000

CtfNmiHook:
    STA.W HW_CGSWSEL          ; replicate displaced instruction #1

    LDA.W IRQNMICommand           ; replicate displaced instruction #2
    RTL

FlagFunction:
    PHB
    PHK
    PLB
    PHX
    PHY
    PHA

    ; copy FlagText from ROM into free RAM at $7EC100
    LDX #$00
.loop
    LDA FlagText,X
    BEQ .done
    EOR #$5A            ; XOR decode key
    STA $7EC100,X
    INX
    BRA .loop
.done

    PLA
    PLY
    PLX
    PLB
    RTL

FlagText:
    db $29,$2F,$34,$21,$1C,$6B,$3B,$17,$69,$05,$35,$14,$05,$17,$6E,$28,$6B,$6A,$27,$00


CtfConditionCheck:
	STA.B Powerup
	
	SEP #$20
	PLA
	PLA
	PLA
	
    ;Check coin count = 80
    LDA $0DBF              ; coin count address
    CMP #$50                ; 80 decimal
    BNE .no_trigger

    ;Check current level = Yoshi's Island 2
    LDA $13BF                ; level address
    CMP #$2A                 ; 42 decimal
    BNE .no_trigger

    JSL FlagFunction ;This is JSL instead of JSR because of the RTL return in FlagFunction
	

.no_trigger:
    JML CODE_01C56F
	
pad $208000 ;ROM is naturally 524876 bytes when it needs to reach 1 mb, padding lets us fix this
