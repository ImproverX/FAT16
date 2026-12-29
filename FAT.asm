;(перед компилированием преобразовать в KOI-8R)
CMSTR:	.EQU	00080h	; буфер командной строки
PAR1:	.EQU	0005Ch
PAR2:	.EQU	0006Ch
CDATE:	.EQU	05D9Dh	; = 29.12.2026
CTIME:	.EQU	000E0h	; = 00:07:00
;
	.ORG	00100H
START:	LXI  D, ABOUT
	CALL	L_PRNT
	CALL	FS_RST	; сброс ФС
	LXI  D, ST_FAT
	JC	L_PRNT	; >> вывод ошибки и выход
;
	LXI  D, ALLFILS
	CALL	C_DIR	; команда DIR *
	LXI  H, CDATE
	SHLD	FDATE
	LXI  H, CTIME
	SHLD	FTIME
;
; ===== основной цикл =====
;
MAIN:	LXI  D, PROMPT	;***
	CALL	L_PRNT	;***
	LXI  H, CWD
	CALL	PRINT0	; вывод имени текущей директории
	MVI  A, '>'
	CALL	PRINTA
	LXI  D, CMSTR
	PUSH D
M1:	INR  E
M3:	PUSH D
	CALL	KBDIN		; ввод символа без эха (через BDOS 06h)
	POP  D
	CPI  00Dh	; <ВК>
	JZ	M2
	CPI  00Ah	; <ПС>
	JZ	M2
	CPI  07Fh	; <ЗБ>
	JZ	M4
	CPI  020h		; отсекаем все управляющие символы < 20h (F1..F4, стрелки, ТАБ, АР2)
	JC	M3
	MOV  B, A		; сохраняем символ
	MVI  A, 0FEh		; защита от переполнения буфера CMSTR (0080h..00FFh)
	CMP  E
	JC	M3
	MOV  A, B
	STAX D
	CALL	PRINTA		; печатаем только принятый символ
	JMP	M1	; цикл ввода команды
;	
M4:	MVI  A, 081h
	CMP  E
	JNC	M3		; начало строки -> игнорируем ЗБ
	DCR  E
	MVI  A, 008h		; влево
	CALL	PRINTA
	MVI  A, ' '		; затираем символ на экране
	CALL	PRINTA
	MVI  A, 008h		; снова влево
	CALL	PRINTA
	JMP	M3
;
M2:	XRA  A
	STAX D		; запись нуля в конец
	DCR  E
	MVI  A, 07Fh
	ANA  E
	POP  D
	STAX D		; запись длинны команды
	STA	L_GO+1
	PUSH D
	LXI D,	NEWLINE
	CALL	L_PRNT
	POP  D		;LXI  D, CMSTR
	LDAX D
	CPI  003h
	JC	L_HELP	; <3 >> help
L_PARM:	LXI  H, T_CMD
	MVI  C, 0
L_PR0:	MOV  A, C
	CPI  12		; количество команд в списке
	JNC	L_HELP	; >>
	LXI  D, CMSTR+1
	MVI  B, 003h	; проверяемая длинна команды
L_LP0:	LDAX D
	CMP  M
	JNZ	L_NXTC	; следующая команда
	INX  D
	INX  H
	DCR  B
	JNZ	L_LP0
	LXI  H, MAIN	; адрес возврата
	PUSH H		; в стек
	LXI  H, T_CMDL
	MOV  A, C
	ADD  A
	MOV  E, A
	MVI  D, 000h
	DAD  D
	MOV  A, M
	INX  H
	MOV  H, M
	MOV  L, A
	LXI  D, CMSTR+4
L_SKP:	LDAX D
	CPI  ' '
	JNZ	L_GO	; нашли первый символ параметра или 00h (конец строки)
	INX  D
	JMP	L_SKP
;
L_GO:	MVI  A, 004h	; длинна КС	
	PCHL
;
L_NXTC:	INX  H
	DCR  B
	JNZ	L_NXTC
L_NXT1:	INR  C
	JMP	L_PR0
;
; ===== конец основного цикла =====
;
T_CMD:	.DB "DIR", "CP ", "RUN", "DEL", "ERA"
	.DB "CD ", "MD ", "RD ", "REN", "EXI"
	.DB "ATR", "DT "
;
T_CMDL:	.DW P_DIR	; ссылки на ПП команд
	.DW P_COPY
	.DW P_RUN
	.DW P_DEL
	.DW P_DEL
	.DW P_CD
	.DW P_MD
	.DW P_RD
	.DW P_REN
	.DW P_EXIT	; выход
	.DW P_ATR
	.DW P_DT
;
;-----------------------------------------------------------------------
L_HELP:	LXI  D, SHELP
	CALL	L_PRNT
	JMP	MAIN
;
;-----------------------------------------------------------------------
P_DIR:	LDAX D		; читаем первый символ параметра (00h если параметров нет)
	ORA  A
	JNZ	C_DIR	; DE указывает на маску
	LXI  D, ALLFILS
	JMP	C_DIR
;
;-----------------------------------------------------------------------
P_CD:	LDAX D		; читаем первый символ параметра
	ORA  A
	JZ	L_ERRF	; параметров нет -> ошибка
	CALL	FS_CHDIR; DE указывает на путь
	JC	L_ERRF
	RET
;
;-----------------------------------------------------------------------
P_RUN:	LDAX D
	ORA  A
	JZ	L_ERRF	; нет параметров
	LXI  H, BUFF
	PUSH H		; сохраняем ссылку на ИФ
L_RN0:	LDAX D
	ORA  A
	JZ	L_RN1	; до конца строки (00h)
	CPI  ' '
	JZ	L_RN1	; или до пробела
	MOV  M, A
	INX  H
	INX  D
	JMP	L_RN0	; переносим имя запускаемого файла в BUFF
;
L_RN1:	MVI  M, 0	; добавляем ноль в конце имени
	LXI  H, CMSTR
	PUSH H
	MVI  C, 0FFh	; счётчик
L_RN2	INX  H
	LDAX D
	MOV  M, A
	INX  D
	INR  C
	ORA  A
	JNZ	L_RN2	; сдвиг параметра, до 0
	INX  H
	MVI  M, 0	; ещё один 0 в конец
	POP  H		; << CMSTR
	MOV  M, C	; длина параметров
	INX  H
L_RN3:	LXI  D, PAR1
	CALL	CPAR2	; копирование параметра 1
	LXI  D, PAR2
	CALL	CPAR2	; копирование параметра 2
	POP  H		; << BUFF
L_RN4:	MOV  A, M
	ORA  A
	JZ	L_RNEX	; >> нет расширения
	INX  H
	SUI  '.'
	JNZ	L_RN4	; ищем точку
	MOV  D, A	;
	MOV  E, A	; DE = 0
	MOV  A, M
	CPI  'R'
	JZ	L_RN5
	INR  D		; D = 1 (com)
	CPI  'C'
	JNZ	L_ERRF	; не ROM и не COM файл
L_RN5:	INX  H
	MOV  A, M
	CPI  '0'
	JNZ	L_RN51
	MOV  A, D	; встречен '0'
	ORA  A
	JNZ	L_ERRF	; если D != 0 (была 'C' -> ".C0M") -> ошибка
	JMP	L_RN6
;
L_RN51:	INR  E		; E = 1 (rom/com, старт с 0100h)
	CPI  'O'
	JNZ	L_ERRF	; не ROM и не COM файл
L_RN6:	INX  H
	MOV  A, M
	CPI  'M'
	JNZ	L_ERRF	; не ROM и не COM файл
	INX  H		; проверяем, что после 'M' строка закончилась (00h)
	MOV  A, M
	ORA  A
	JNZ	L_ERRF
L_RN8:	MOV  A, E	
	STA	MVR2+2	; адрес запуска в MOVER = 0000h/0100h
	STA	LxR5+2	; адрес загрузки = 0000h/0100h
	PUSH D
	MOV  B, D	; передаём признак типа (1=COM, 0=ROM/R0M) в B
	LXI  D, BUFF
	CALL	L_FLD	; загрузка файла в буфер (там проверяется ограничение на размер)
	POP  B
	JC	L_ERRF	; файл не найден
	INX  H		; HL = после загруженного файла
	SHLD	MVR0+1	; -- пересылка в 0100h
	SHLD	LxRST+1	; адрес ПП перемещения
	MOV  A, B
	DI
	ORA  A
	JNZ	L_RN7	; >> (com)
	OUT  010h	; отключение КД (для ROM)
	OUT  011h
	STA	LxR2	; затираем DAD SP
	MVI  A, 0C9h	; =RET
	STA	00038h	; (RST 7)
	PUSH D		; сохраняем FLEN
	EI		; запись палитры и опрос клавиатуры
	HLT
	DI
	LXI  H, 02D80h	; загружаем цвет 1 в L и цвет 2 в H
	LXI  D, 0100Fh	; D - счётчик, E - физ.цвет
L_PL16:	MOV  A, E
	OUT     002h	; палитра -- выбор математического цвета
	ANI     002h
	MOV  A, L	; A = L, если (физ.цвет & 06) = 0
	JZ      L_COL1
	MOV  A, H	; и A = H, если (физ.цвет & 06) <> 0
L_COL1:	OUT     00Ch	; палитра -- установка физического цвета
	PUSH PSW
	POP  PSW
	PUSH PSW
	POP  PSW	; задержка
	DCR  E
	DCR  D		; (счётчик -1)
	OUT     00Ch	; палитра -- установка физического цвета, ещё раз
	JNZ     L_PL16	; цикл установки палитры, 16 раз
	XRA  A
	OUT     002h	; в порт B -- цвет бордюра
	DCR  A
	OUT     003h	; в порт А -- входы ие7 = 0FFh (сдвиг экрана)
	POP  D		; DE = FLEN
L_RN7:	POP  H		; очистка стека от адреса возврата
	LXI  H, 0000h
LxR2:	DAD SP		; меняется на NOP в случае ROM/R0M
	SHLD	MVR1+1	; ... <SP>
	PUSH D
	MVI  C, 18	; размер ПП перемещения
	LXI  D, MOVER	; откуда
	LHLD	LxRST+1	; куда
L_R1:	LDAX D
	MOV  M, A
	INX  D
	INX  H
	DCR  C
	JNZ	L_R1	; копирование ПП перемещения
	POP  D		; = FLEN
LxR5:	LXI  H, 0100h	; куда перемещать
	INX  D
	XRA  A		; сброс признака С
	MOV  A, D
	RAR
	MOV  B, A
	MOV  A, E
	RAR
	MOV  C, A	; BC = FLEN/2 -- сколько перемещать
	LXI SP, BufLD	; откуда
LxRST:	JMP	0000h	; поехали! (адрес меняется)
;
L_RNEX:	MVI  M, '.'
	INX  H
	PUSH H
	MVI  M, 'C'
	INX  H
	MVI  M, 'O'
	INX  H
	MVI  M, 'M'
	INX  H
	MVI  M, 0
	LXI  D, BUFF
	CALL	FS_FNDF	; поиск первого файла <ИФ>.COM
	POP  H
	LXI  D, 0101h	; (com)
	JNC	L_RN8	; >>
	PUSH H
	MVI  M, 'R'
	LXI  D, BUFF
	CALL	FS_FNDF	; поиск первого файла <ИФ>.ROM
	POP  H
	LXI  D, 0001h	; (rom)
	JNC	L_RN8	; >>
	INX  H
	MVI  M, '0'
	LXI  D, BUFF
	CALL	FS_FNDF	; поиск первого файла <ИФ>.ROM
	LXI  D, 0000h	; (r0m)
	JNC	L_RN8	; >>
	JMP	L_ERRF
;
L_FLD:	PUSH B
	CALL	F_OPEN	; открываем файл из DE 	<< загрузка файла в память //LXI  D, RFILE
	POP  B
	JC	L_FLNO	; файл не найден
	LHLD	FLENH
	MOV  A, H
	ORA  L
	JNZ	L_FLBG	; >64Кб -- сразу большой файл
	MOV  A, B	; проверка размера:  COM <= 32к-1 (7FFFh), ROM/R0M <= 56к-1 (0DFFFh)
	ORA  A		; com?
	MVI  A, 0DFh
	JZ	L_FLD0	; rom/r0m -> 56к-1
	MVI  A, 07Fh	; com -> 32к-1
L_FLD0:	LHLD	FLEN	; 16-битная длина
	CMP  H
	JC	L_FLBG	; >= лимита -- большой файл
	MOV  A, H
	CPI  09Fh - (BufLD / 256)	; хвост ROM/R0M попадёт на КД?
	JC	L_FLD1	; -> нет
	DI
	XRA  A
	OUT  010h	; отключаем КД
L_FLD1:	PUSH H
	PUSH H
	POP  B		; размер файла
	LXI  H, BufLD	; куда грузить
	CALL	F_READ	; читаем файл в память
	POP  D		; DE = FLEN
	RET		;RC		; если F_READ вернула ошибку диска -> выход с C=1
;	MOV  A, L
;	ORA  A		; проверяем: L уже равен 00h (размер файла кратен 256)?
;	RZ		; да -> хвост добивать не нужно, L уже 00h!
;	MVI  A, 01Ah
;L_FL0:	MOV  M, A
;	INR  L
;	JNZ	L_FL0	; дополняем файл значениями 1А
;	MOV  L, E	; HL = последний адрес в памяти +1
;	RET
;
MOVER:	POP  D
	MOV  M, E
	INX  H
	MOV  M, D
	INX  H
	DCX  B
	MOV  A, C
	ORA  B
MVR0:	JNZ	MOVER
MVR1:	LXI  SP, 0000h
	EI
MVR2:	JMP	0100h
;	
; ====================================================
; Двустороннее поблочное копирование (порциями по 32 КБ):
;   CP <маска_FAT> [D:][маска_CPM]    -- FAT16 -> CP/M
;   CP <D:маска_CPM> [маска_FAT]      -- CP/M  -> FAT16
; ====================================================
P_COPY:	LDAX D
	ORA  A
	JZ	L_ERRF		; нет параметров
	PUSH D			; сохраняем начало 1-го параметра
	XRA  A
	STA	CPCNT+1		; счётчик файлов = 0
	XCHG			; HL = начало 1-го параметра
	LXI  D, PAR1
	CALL	CPAR
	JNZ	CPY_ER0		; ошибка диска в 1-м параметре
	PUSH H			; сохраняем позицию пробела/00h после 1-го параметра
	LXI  D, PAR2
	CALL	CPAR
	POP  D			; DE = позиция пробела/00h после 1-го параметра
	JNZ	CPY_ER0		; ошибка диска во 2-м параметре
	XRA  A
	STAX D			; терминируем 1-й параметр нулём ПОСЛЕ разбора PAR2
	POP  H			; HL = начало 1-го параметра
	LDA	PAR1
	ORA  A
	JNZ	CPM2FAT		; PAR1[0] != 0 -> CP/M -> FAT16
	; --- ВЕТКА 1: FAT16 -> CP/M ---
	SHLD	CPY_MSK+1	; запоминаем адрес маски источника (уже терминирована)
	CALL	CPY_MSK
	CALL	F_OPEN
	JC	CPY04
CPY01:	XRA  A			; номер диска = 0 (не задан)
	LXI  H, FNAME
	CALL	CPY_FCB		; печать "SRC -> D:DST...", сборка FCB в BUFF
	MVI  C, 19
	CALL	BDOS_BF		; удалить старый файл CP/M
	MVI  C, 22
	CALL	BDOS_BF		; создать новый файл CP/M
	INR  A
	JZ	SAVEER		; каталог CP/M полон
F2C_LP:	LXI  H, BufLD
	LXI  B, 08000h		; порция 32 КБ
	CALL	F_READ
	JC	F2C_RDE
	LXI  B, BufLD
	MOV  A, L
	SUB  C
	MOV  E, A
	MOV  A, H
	SBB  B
	MOV  D, A		; DE = прочитано байт (0..32768)
	ORA  E
	JZ	F2C_EOF		; конец файла
	MOV  A, L
	ANI  07Fh
	JZ	F2C_ALN
F2C_PAD:MVI  M, 01Ah		; добивка хвоста 128-байтного сектора CP/M
	INX  H
	MOV  A, L
	ANI  07Fh
	JNZ	F2C_PAD
F2C_ALN:			; HL кратен 128; BufLD кратен 256 -> BC = (HL-BufLD)/128
	MOV  A, H
	SUI  BufLD/256		; X = разница страниц
	MOV  C, A
	MVI  B, 0
	MOV  A, L
	RAL			; CY = бит 7 регистра L (1 если +128 байт, 0 если кратно 256)
	MOV  A, C
	RAL			; BC = (HL - BufLD) / 128
	MOV  C, A
	MOV  A, B
	RAL
	MOV  B, A		; BC = число записей CP/M (0..256)
	LXI  D, BufLD
F2C_WR:	PUSH B
	PUSH D
	MVI  C, 01Ah		; Set DMA = DE
	CALL	5
	MVI  C, 21		; Write Sequential
	CALL	BDOS_BF
	POP  D
	POP  B
	ORA  A
	JNZ	SAVEER
	LXI  H, 128
	DAD  D
	XCHG
	DCX  B
	MOV  A, B
	ORA  C
	JNZ	F2C_WR
	JMP	F2C_LP
;
F2C_EOF:MVI  C, 16		; Close File CP/M
	CALL	BDOS_BF
	CALL	CPY_OK
CPY05:	CALL	CPY_MSK
	CALL	F_OPNN
	JNC	CPY01
CPY04:	LXI  D, CPDONE		; "Скопировано файлов:"
	CALL	L_PRNT
CPCNT:	MVI  A, 0		; ещё один счётчик файлов
	DAA
	JMP	PRHEX		; вывод количества
;
CPY_MSK:LXI  D, 0000h
	RET
;
CPY_ER0:POP  D
	JMP	L_ERRF
;
F2C_RDE:LXI  D, ERROR
	CALL	L_PRNT
	MVI  C, 16
	CALL	BDOS_BF
	MVI  C, 19		; удаление ошибочного файла
	CALL	BDOS_BF
	LXI  D, NEWLINE
	CALL	L_PRNT
	JMP	CPY04
;
SAVEER:	CPI  2
	JNZ	SAVE15
	LXI  D, NOROOM
	CALL	L_PRNT
SAVE15:	LXI  D, ERROR
	CALL	L_PRNT
	LXI  D, NEWLINE
	CALL	L_PRNT
	MVI  C, 16
	CALL	BDOS_BF
	MVI  C, 19
	CALL	BDOS_BF
	JMP	CPY04
;
	; --- ВЕТКА 2: CP/M -> FAT16 ---
CPM2FAT:LDA	PAR2
	ORA  A
	JNZ	Z_UNC		; CP/M -> CP/M в разработке
	LXI  D, BUFDIR		; временный DMA (128 байт) для Search First / Next
	CALL	SET_DMA
	LXI  H, BufLD		; сюда складываем список найденных имён (по 11 байт)
	SHLD	C2F_PTR+1
	XRA  A
	STA	C2F_CNT+1
	LXI  D, PAR1
	MVI  C, 17		; Search First
	CALL	5
C2F_SL:	CPI  0FFh
	JZ	C2F_GO
	ADD  A			; *32 -> смещение записи в BUFDIR
	ADD  A
	ADD  A
	ADD  A
	ADD  A
	MOV  E, A
	MVI  D, 0
	LXI  H, BUFDIR+1
	DAD  D
	XCHG			; DE = найденное имя (11 байт)
	LHLD	C2F_PTR+1
	MVI  C, 11
C2F_CP:	LDAX D
	ANI  07Fh		; сброс атрибутных битов CP/M (R/O, SYS)
	MOV  M, A
	INX  D
	INX  H
	DCR  C
	JNZ	C2F_CP
	SHLD	C2F_PTR+1
	LXI  H, C2F_CNT+1
	INR  M
	JZ	C2F_GO
	LXI  D, PAR1
	MVI  C, 18		; Search Next
	CALL	5
	JMP	C2F_SL
;
C2F_GO:	LHLD	C2F_PTR+1	; конец списка имён = базовый адрес буфера данных
	SHLD	C2F_BLK+1	; подставляем адрес прямо в LXI D в начале C2F_BLK
	SHLD	C2F_WRB+1	; подставляем адрес прямо в LXI H в начале C2F_WRB
	LXI  H, BufLD		; возвращаем указатель чтения списка на начало BufLD
	SHLD	C2F_PTR+1
C2F_CNT:MVI  A, 0
	ORA  A
	JZ	CPY04		; файлов не найдено
C2F_FL:
C2F_PTR:LXI  H, BufLD		; HL = текущее 11-байтное имя в списке
	PUSH H
	; Настраиваем FCB в BUFF на чтение исходного файла CP/M
	LDA	PAR1
	STA	BUFF		; диск источника CP/M
	CALL	CPY_FCB		; печать "SRC -> DST...", сборка имени назначения в BUFF+1
	; Формируем ASCIIZ "8.3" из BUFF+1 в FNAMES
	LXI  B, BUFF+1
	CALL	FRN_NM		; [FAT16] копирование ИФ из адреса в BC в FNAME (11 байт) в FNAMES (8.3)
	POP  D			; DE = текущее 11-байтное имя в списке
	LXI  H, BUFF+1
	LXI  B, 11
	CALL	COPY		; копируем имя источника в BUFF+1
	XCHG			; HL = следующее имя в списке
	SHLD	C2F_PTR+1
	LXI  H, BUFF+12
	LXI  B, 36-12
	CALL	ZEROMEM		; [FAT16] очищаем хвост FCB
	MVI  C, 15		; Open File CP/M
	CALL	BDOS_BF
	INR  A
	JZ	C2F_NX
	XRA  A
	STA	BUFF+32		; обнуляем Current Record (CR) после Open File
	LXI  D, FNAMES
	PUSH D
	CALL	F_OPEN		; открываем старый файл на FAT16, если он существует
	CNC	F_DEL		; удаляем его только если F_OPEN вернула C=0 (файл найден)
	POP  D
	CALL	F_CREATE	; создаём и открываем новый файл на FAT16
	JC	C2F_ER
	; --- Блочное чтение до 32 КБ (256 секторов CP/M) и сброс в FAT16 ---
C2F_BLK:LXI  D, BufLD		; сюда записывается реальный базовый адрес буфера
	LXI  B, 256		; порция до 256 секторов CP/M (32 КБ)
C2F_RD:	PUSH B
	PUSH D
	CALL	SET_DMA		; Set DMA = DE
	MVI  C, 20		; Read Sequential CP/M
	CALL	BDOS_BF
	POP  D
	POP  B
	ORA  A
	JZ	C2F_NXT		; A == 0 -> сектор прочитан успешно
	DCR  A
	JNZ	C2F_ER		; A >= 2 -> ошибка чтения CP/M
	CALL	C2F_WRB		; A == 1 (EOF) -> записываем прочитанный остаток в FAT16
	JC	C2F_ER
	CALL	F_CLOSE		; закрываем файл на FAT16
	JC	C2F_ER
	MVI  C, 16		; закрываем файл CP/M
	CALL	BDOS_BF
	CALL	CPY_OK
C2F_NX:	LXI  H, C2F_CNT+1
	DCR  M
	JNZ	C2F_FL
	JMP	CPY04
;
C2F_NXT:LXI  H, 128
	DAD  D
	XCHG			; DE += 128
	DCX  B
	MOV  A, B
	ORA  C
	JNZ	C2F_RD		; продолжаем читать до 256 секторов
	CALL	C2F_WRB		; буфер 32 КБ полон -> сбрасываем в FAT16
	JNC	C2F_BLK		; и читаем следующую порцию 32 КБ
C2F_ER:	CALL	F_DEL		; удаляем недописанный файл с FAT16
	MVI  C, 16
	CALL	BDOS_BF
	LXI  D, ERROR
	CALL	L_PRNT
	JMP	CPY04
;
	; --- Вспомогательные подпрограммы CPM2FAT ---
C2F_WRB:LXI  H, BufLD		; сюда записывается тот же базовый адрес
	MOV  A, E
	SUB  L
	MOV  C, A
	MOV  A, D
	SBB  H
	MOV  B, A		; BC = количество прочитанных байт (0..32768)
	JMP	F_WRITE		; при BC == 0 F_WRITE сразу вернёт C=0
;
SET_DMA:MVI  C, 01Ah		; установка DMA = DE
	JMP	5
;
; --- Вспомогательные подпрограммы P_COPY ---
BDOS_BF:LXI  D, BUFF		; вызов BDOS функции C с FCB в BUFF
	JMP	5
;
CPY_OK:	LXI  D, OK		; печать " OK" и инкремент счётчика файлов
	CALL	L_PRNT
	LXI  H, CPCNT+1
	INR  M
	RET
;
; Печать "D:SRC -> D:DST..." и сборка FCB назначения в BUFF
; Вход: A= диск, HL= адрес 11 байт имени источника
CPY_FCB:PUSH H
	CALL	PRN_NFD		; печатаем имя источника
	POP  D			; DE = имя источника (11 байт)
	LXI  H, BUFF+1
	LXI  B, 11
	CALL	COPY		; копируем в BUFF+1
	LXI  H, PAR2
	LXI  D, BUFF
	MVI  B, 12
CF_LP1:	MOV  A, M
	CPI  '?'
	JZ	CF_SK1
	STAX D			; накладываем PAR2 поверх BUFF
CF_SK1:	INX  H
	INX  D
	DCR  B
	JNZ	CF_LP1
	XCHG			; HL = BUFF+12
	LXI  B, 36-12
	CALL	ZEROMEM		; чистим хвост FCB (ZEROMEM из FAT16.inc)
	LXI  D, ARROW
	CALL	L_PRNT
	LXI  H, BUFF
	MOV  A, M
	INX  H
	CALL	PRN_NFD		; печатаем имя назначения
	LXI  D, DOT3
	JMP	L_PRNT
;
;-----------------------------------------------------------------------
P_DEL:	LDAX D
	ORA  A
	JZ	L_ERRF		; нет параметров -> ошибка
	MOV  H, D
	MOV  L, E
	SHLD	DLxMSK+1	; сохраняем адрес маски поиска
PDL_TR:	MOV  A, M		; обрезаем маску нулём по первому пробелу / нулю / табуляции
	CPI  ' '+1
	JC	PDL_TR0
	INX  H
	JMP	PDL_TR
;
PDL_TR0:XRA  A
	MOV  M, A
	STA	DLxCNT+1	; счётчик удалённых файлов = 0
	CALL	F_OPEN		; открываем первый файл по маске (проверяет атрибуты и настраивает FATTR)
	JC	L_ERRF		; ни одного файла не найдено -> "Ошибка"
PDL_LP:	LXI  H, FNAME
	CALL	PRN_NF		; печатаем имя удаляемого файла
	LXI  D, DOT3
	CALL	L_PRNT		; "..."
	CALL	F_DEL		; удаляем открытый файл (BUFDIR и позиция сканирования не тронуты!)
	JC	PDL_ER		; >> Read-Only или ошибка диска
	LXI  D, OK
	CALL	L_PRNT		; " OK" + NEWLINE
	LXI  H, DLxCNT+1
	INR  M			; считаем только успешно удалённые
	CALL	L_FRCL		; очищаем параметры закрытого файла перед следующим поиском (требуется перед FS_OPEN)
DLxMSK:	LXI  D, 0		; DE = маска поиска
	CALL	FS_FNFN		; продолжаем сканирование каталога со следующей записи!
	JC	PDL_OK		; файлы по маске закончились -> выход (C=0 после MAIN не проверяется)
	CALL	FS_OPEN		; открываем найденный файл
	JMP	PDL_LP
;
PDL_ER:	LXI  D, ERROR		; "Ошибка"
	CALL	L_PRNT
	LXI  D, NEWLINE
	CALL	L_PRNT
PDL_OK:	LXI  D, DLDONE		; "Удалено файлов: "
	CALL	L_PRNT
DLxCNT:	MVI  A, 0		; счётчик (BCD после DAA)
	DAA
	JMP	PRHEX		; печать счётчика и выход из команды
;
; ====================================================
; Переименование файла(ов) на FAT16:
;   REN <старое_имя/маска> <новое_имя/маска>
; ====================================================
P_REN:	LDAX D
	ORA  A
	JZ	L_ERRF		; нет 1-го параметра -> ошибка
	XCHG			; HL = адрес 1-го параметра
	SHLD	PRN_M1+1	; сохраняем адрес 1-го параметра (маски источника)
PRN_S1:	MOV  A, M		; ищем конец 1-го параметра (до символа <= 20h)
	CPI  ' '+1
	JC	PRN_E1
	INX  H
	JMP	PRN_S1
;
PRN_E1:	ORA  A
	JZ	L_ERRF		; конец строки -> нет 2-го параметра -> ошибка
	PUSH H			; сохраняем позицию конца 1-го параметра
PRN_S2:	MOV  A, M		; пропускаем разделители до 2-го параметра
	ORA  A
	JZ	PRN_ER0		; после пробелов конец строки -> нет 2-го параметра
	CPI  ' '+1		; пробел/таб -- разделитель
	JNC	PRN_P2
	INX  H
	JMP	PRN_S2
;
PRN_P2:	LXI  D, PAR2		; разбираем 2-й параметр в FCB-формат PAR2
	CALL	CPAR2
	JNZ	PRN_ER0		; ошибка формата во 2-м параметре
	MOV  A, M		; после 2-го параметра не должно быть 3-го
	ORA  A
	JNZ	PRN_ER0
	LDA	PAR2		; диск (A:..H:) в REN не допускается
	ORA  A
	JNZ	PRN_ER0
	POP  H			; восстанавливаем конец 1-го параметра
	MVI  M, 0		; терминируем 1-й параметр нулём
;
	CALL	PRN_M1		; DE = адрес 1-го параметра
	CALL	F_OPEN		; открываем первый файл по маске
	JC	L_ERRF		; ни одного файла не найдено -> "Ошибка"
PRN_LP:	; 1) Накладываем шаблон PAR2+1 поверх FNAME (11 байт) -> BUFF+1 (11 байт)
	LXI  H, FNAME
	LXI  D, PAR2+1
	LXI  B, BUFF+1
	MVI  A, 11
PRN_BL:	PUSH PSW
	LDAX D
	CPI  '?'
	JNZ	PRN_CH
	MOV  A, M		; '?' -> берём символ из исходного FNAME
PRN_CH:	STAX B
	INX  H
	INX  D
	INX  B
	POP  PSW
	DCR  A
	JNZ	PRN_BL
	; 2) Сырое новое имя BUFF+1 (11 байт) -> ASCIIZ "8.3" в PAR1
	LXI  B, BUFF+1
	LXI  D, BUFF+12		; временный приёмник 11 байт (не портим FNAME!)
	LXI  H, PAR1
	MVI  A, 8
	CALL	L_NFCP
	MVI  M, '.'
	INX  H
	MVI  A, 3
	CALL	L_NFCP
	MVI  M, 0
	; 3) Печатаем "OLD.EXT -> NEW.EXT..."
	LXI  H, FNAME
	CALL	PRN_NF		; старое имя (11 байт)
	LXI  D, ARROW
	CALL	L_PRNT		; " -> "
	LXI  H, BUFF+1
	CALL	PRN_NF		; новое имя (11 байт!)
	LXI  D, DOT3
	CALL	L_PRNT		; "..."
	; 4) Выполняем переименование
	LXI  D, PAR1
	CALL	F_REN
	JC	PRN_FL
	LXI  D, OK
	CALL	L_PRNT		; " OK" + NEWLINE
	JMP	PRN_NX
;
PRN_FL:	LXI  D, ERROR
	CALL	L_PRNT		; " Ошибка"
	LXI  D, NEWLINE
	CALL	L_PRNT
PRN_NX:	CALL	L_FRCL		; очищаем хэндл перед поиском следующего файла
PRN_M1:	LXI  D, 0		; DE = маска поиска (адрес подставлен SHLD)
	CALL	FS_FNFN		; ищем следующий файл по маске
	RC			; файлы закончились -> возврат в MAIN
	CALL	FS_OPEN		; открываем следующий файл
	JMP	PRN_LP
;
PRN_ER0:POP  H			; снимаем сохранённую позицию 1-го параметра
	JMP	L_ERRF
;
;------------------------------------------------------------
P_MD:	LDAX D
	ORA  A
	JZ	L_ERRF		; нет параметра -> ошибка
	CALL	FS_MD		; DE = имя новой директории
	JC	L_ERRF
	RET
;
;------------------------------------------------------------
P_RD:	LDAX D
	ORA  A
	JZ	L_ERRF		; нет параметра -> ошибка
	CALL	FS_RD		; DE = имя удаляемой директории
	JC	L_ERRF
	RET
;
P_ATR:
P_DT:
Z_UNC:	LXI  D, UNDERC	; функция в разработке
	CALL	L_PRNT
	RET
;	
P_EXIT:	LXI  D, OK
	CALL	L_PRNT
	POP  H
	RET
;
L_ERRF:	LXI  D, ERROR
	CALL	L_PRNT
	XRA  A
	INR  A		; снятие признака Z
	RET
;
L_FLNO:	LXI  D, NOFOUND
L_FLN1:	CALL	L_PRNT
	STC		; Выставляем признак С
	RET
;
L_FLBG:	LXI  D, BGFILE	; большой файл
	JMP	L_FLN1
;
; ====================================================
; Разбор параметра с подстановкой "???????????" если имя не задано
; ====================================================
CPAR:	PUSH D
	CALL	CPAR2		; разбор параметра (HL -> DE)
	POP  D
	RNZ			; если CPAR2 вернула ошибку (Z=0) -> сразу выходим с Z=0
	INX  D
	LDAX D
	CPI  ' '
	JNZ	CPAR_OK		; имя задано -> выход
	MVI  C, 11
	MVI  A, '?'
	CALL	CP_FL		; имя пустое (только диск или нет параметра) -> 11 '?'
CPAR_OK:XRA  A			; гарантируем Z=1 (успех)
	RET
;
; ====================================================
; Разбор параметра в формат FCB CP/M (12 байт: диск + 8.3)
; Вход:  HL = позиция в командной строке, DE = буфер FCB (12 байт)
; Выход: HL = указатель на пробел/00h после параметра
;        Z=1 -- успех, Z=0 -- ошибка (буква диска или лишняя точка)
; ====================================================
CPAR2:	PUSH D			; [начало FCB]
	XRA  A
	STAX D			; диск = 0 (по умолчанию)
	INX  D
	MVI  C, 11
	MVI  A, ' '
	CALL	CP_FL		; заранее заполняем 11 байт имени и расширения пробелами
	POP  D			; DE = начало FCB
CP_SP:	MOV  A, M		; пропускаем ведущие пробелы
	ANA  A
	RZ			; конец строки (параметра нет) -> Z=1
	CPI  ' '
	JNZ	CP_DR
	INX  H
	JMP	CP_SP
;
CP_DR:	INX  H			; проверяем второй символ на ':'
	MOV  A, M
	DCX  H
	CPI  ':'
	JNZ	CP_NM		; буквы диска нет -> сразу к имени
	MOV  A, M
	ANI  0DFh		; a..h -> A..H
	SUI  'A'
	JC	CP_ER		; < 'A' -> ошибка
	CPI  8
	JNC	CP_ER		; >= 'I' -> ошибка
	INR  A			; 1..8 ('A'..'H')
	STAX D			; записываем номер диска в FCB[0]
	INX  H			; пропускаем букву и ':'
	INX  H
CP_NM:	INX  D			; DE -> FCB+1 (поле имени, 8 байт)
	MVI  C, 8
	CALL	CP_SEC		; парсим имя (до 8 символов)
	CPI  '.'
	JNZ	CP_OK		; точки нет -> расширение уже заполнено пробелами, Z=1!
	INX  H			; пропускаем '.'
	CALL	CP_AD		; DE += C (переходим на FCB+9, поле расширения)
	MVI  C, 3
	CALL	CP_SEC		; парсим расширение (до 3 символов)
	ANA  A
	JZ	CP_OK		; конец строки -> успех (Z=1)
	CPI  ' '
	JNZ	CP_ER		; не пробел (значит вторая точка!) -> мотаем до пробела и возвращаем Z=0
CP_OK:	XRA  A			; гарантируем Z=1
	RET
;
CP_ER:	MOV  A, M		; ошибка диска: проматываем параметр до пробела или 00h
	ANA  A
	JZ	CP_ER1
	CPI  ' '
	JZ	CP_ER1
	INX  H
	JMP	CP_ER
;
CP_ER1:	INR  A			; гарантируем Z=0 (признак ошибки)
	RET
;
; --- Парсинг одной секции (до C символов) из [HL] в [DE] ---
CP_SEC:	MOV  A, M
	ANA  A
	RZ			; конец строки
	CPI  ' '
	RZ			; пробел (конец параметра)
	CPI  '.'
	RZ			; разделитель расширения
	INX  H
	CPI  '*'
	JZ	CP_WL		; '*' -> заполняем остаток секции '?' и пропускаем хвост
	CPI  'a'		; перевод a..z -> A..Z
	JC	CP_ST
	CPI  'z'+1
	JNC	CP_ST
	ANI  0DFh
CP_ST:	STAX D
	INX  D
	DCR  C
	JNZ	CP_SEC
CP_SKP:	MOV  A, M		; пропускаем лишние символы секции (если > 8 или > 3)
	ANA  A
	RZ
	CPI  ' '
	RZ
	CPI  '.'
	RZ
	INX  H
	JMP	CP_SKP
;
CP_WL:	MVI  A, '?'		; заполняем оставшиеся C байт секции '?'
	CALL	CP_FL
	MVI  C, 0		; остаток секции = 0 (для корректного CP_AD)
	JMP	CP_SKP
;
CP_FL:	STAX D			; заполнение C байт по адресу DE символом A
	INX  D
	DCR  C
	JNZ	CP_FL
	RET
;
CP_AD:	MOV  A, E		; DE += C
	ADD  C
	MOV  E, A
	RNC
	INR  D
	RET
;
; ====================================================
;
; содержимое директории
; вход: DE -- ссылка на строку с маской файлов
;
C_DIR:	LXI  H, 01804h		; H = 24 (D_CNTR, счётчик строк до паузы), L = 4 (D_CNTC, счётчик записей в строке)
	SHLD	D_CNTC
	CALL	FS_FNDF		; поиск первого файла
	JC	C_DIRNO		; нет файлов ->>
C_DIR1:	PUSH D			; сохр. ссылку на маску файлов
	MVI  B, 8
	CALL	PRINTN		; имя (8 символов с паддингом)
	MVI  A, ' '
	CALL	PRINTA
	MVI  B, 3
	CALL	PRINTN		; расширение (3 символа с паддингом)
	MVI  A, ' '
	CALL	PRINTA
	MOV  A, M		; атрибут (HL = запись+11)
	ANI  010h		; каталог?
	LXI  D, SDIR		; LXI флаги не трогает
	JNZ	C_DIR5		; >>> каталог: печатаем "<DIR>"
	LXI  B, 00014h		; HL = запись+11 -> запись+31 (старший байт размера)
	DAD  B
	XRA  A			; CY=0
	CMP  M			; байт 31
	JNZ	C_DIR4		; файл больше 64к
	DCX  H
	CMP  M			; байт 30
	JNZ	C_DIR4		; файл больше 64к
	DCX  H
	MOV  A, M		; байт 29
	CALL	PRHEX
	DCX  H
	MOV  A, M		; байт 28
	CALL	PRHEX
C_DIR12:LDA	D_CNTC
	DCR  A
	STA	D_CNTC
	JNZ	C_SEP2		; строка не закрыта -- разделитель
	CALL	C_NL		; закрыли строку из 4: NEWLINE, D_CNTC=4
	POP  D			; маска
	CALL	FS_FNDN		; есть ли ещё файлы?
	JNC	C_DIRNL		; есть -> пауза (если 24-я строка) и далее
	RET			; каталог исчерпан -- выход БЕЗ паузы
;
C_DIRNL:PUSH H			; HL = адрес найденной записи -- сохраняем на время паузы
	LDA	D_CNTR
	DCR  A
	STA	D_CNTR
	JNZ	C_DIRNR		; 24 строки не набралось -- без паузы
	PUSH D			; сохраняем маску поиска DE, т.к. BDOS 00005h в KBDIN её портит!
	CALL	KBDIN		; пауза: ждать любую клавишу
	POP  D			; восстанавливаем маску поиска DE
	MVI  A, 24
	STA	D_CNTR		; очередные 24 строки
C_DIRNR:POP  H			; адрес записи следующего файла
	JMP	C_DIR1		; C_DIR1 сам сделает PUSH D
;
C_SEP2:	LXI  D, SEPAR
	CALL	L_PRNT
	POP  D			; маска
	CALL	FS_FNDN		; поиск следующего файла
	JNC	C_DIR1		; HL = адрес следующей записи
	CALL	C_NL		; неполная последняя строка -- закрыть БЕЗ паузы
	RET
;
C_NL:	LXI  D, NEWLINE
	CALL	L_PRNT
	MVI  A, 4
	STA	D_CNTC		; строка закрыта
	RET
;
C_DIR4:	LXI  D, MORE64K
C_DIR5:	CALL	L_PRNT		; "<DIR>" или ">64K"
	JMP	C_DIR12
;
C_DIRNO:LXI  D, NOFILES
	JMP	L_PRNT
;
D_CNTC:	.DB 004h		; счётчик файлов в строке
D_CNTR:	.DB 018h		; счётчик строк до паузы (24)
;
; ====================================================
; Ожидание нажатия любой клавиши (без эха на экран)
; Выход: A = код нажатой клавиши
; ====================================================
KBDIN:	MVI  C, 006h	; прямой консольный ввод/вывод (Direct Console I/O)
	MVI  E, 0FFh	; режим опроса клавиатуры (без вывода символа на экран)
	CALL	00005h	; вызов BDOS
	ORA  A		; A == 0, если клавиша ещё не нажата
	JZ	KBDIN	; ждём нажатия
	RET		; в A -- ASCII-код нажатой клавиши
;
;------------------------------------------------------------------
PRN_NFD:ORA  A
	JZ	PRN_NF	; нет указания номера диска
	ADI  040h
	CALL	PRINTA
	MVI  A, ':'
	CALL	PRINTA
PRN_NF:	LXI  B, 00820h	;MVI  B, 8	; вывод имени файла
			;MVI  C, ' '
PNF0:	MOV  A, M
	INX  H
	CMP  C		; = ' '?
	CNZ	PRINTA
	DCR  B
	JNZ	PNF0	; Вывод 8 символов из adr(HL) без пробелов
	MVI  A, '.'
	CALL	PRINTA
	MVI  B, 3
PNF1:	MOV  A, M
	INX  H
	CALL	PRINTA
	DCR  B
	JNZ	PNF1	; Вывод 3 символов из adr(HL)
	RET
;
PRINTN:	MOV  A, M	; Вывод B символов из adr(HL)
	INX  H
	CALL	PRINTA
	DCR  B
	JNZ	PRINTN
	RET
;
PRINT0:	MOV A,M		; Вывод строки из adr(HL) до кода 00h
	ORA A
	RZ		; >> выход при 00h
	CALL	PRINTA
	INX H
	JMP	PRINT0
;
L_PRNT:	MVI  C, 009h	; Вывод последовательности символов (до "$")
	JMP	00005h
;
PRHEX:	MOV  B, A	; вывод значения A в HEX
	RRC
	RRC
	RRC
	RRC
	CALL	   L_0245
	MOV  A, B
L_0245:	ORI	0F0h	; вывод полубайта в шестнадцатиричном формате
	DAA
	CPI	060h
	SBI	01Fh
PRINTA:	PUSH PSW	; вывод на экран
	PUSH B
	PUSH H
	PUSH D
	MOV  E, A
	MVI  C, 002h	; вывод на экран (1 символ)
	CALL	00005h
	POP  D
	POP  H
	POP  B
	POP  PSW
	RET
;
ST_FAT:	.DB " Ошибка FAT16!$",0
ERROR:	.DB " Ошибка$"
;
ALLFILS:.DB "*.*",0
;
ABOUT:	.DB 01Bh, 05Bh
	.DB " FAT16 для МДОС/РДС Вектор-06ц"
	.DB ", версия 0.7 (c)Improver,2026"
	.DB 0Dh, 0Ah, 0Ah, "$"
PROMPT:	.DB 0DH,0AH,"FAT:$"
SDIR:	.DB " DIR$"
MORE64K:.DB ">64K$"
OK:	.DB " OK"
NEWLINE:.DB 0DH,0AH,"$"
SEPAR:	.DB " | $"
ARROW:	.DB " -> $"
DOT3:	.DB "...$"
NOFILES:.DB "Нет файлов.$"
NOFOUND:.DB " Файл не найден.$"
BGFILE:	.DB " Файл больше 64Кб.$"
NOROOM:	.DB " Нет места на диске.$"
CPDONE:	.DB " Скопировано файлов: $"
DLDONE:	.DB " Удалено файлов: $"
SHELP:	.DB "Список доступных команд:", 0DH,0AH
	.DB "DIR [маска имени файла]"
	.DB " - показать содержимое"
	.DB " текущей директории", 0DH,0AH
	.DB "CD <директория>"
	.DB " - смена директории", 0DH,0AH
	.DB "MD <новое имя>"
	.DB " - создать директорию", 0DH,0AH
	.DB "RD <директория>"
	.DB " - удалить пустую директорию", 0DH,0AH
	.DB "RUN <имя файла>.[COM|ROM|R0M]"
	.DB " - загрузить в память"
	.DB " и запустить выполнение", 0DH,0AH
	.DB "DEL(или ERA) <имя файла>"
	.DB " - удалить файл", 0DH,0AH
	.DB "REN <имя файла>"
	.DB " <новое имя файла>"
	.DB " - "
	.DB "переименовать файл", 0DH,0AH
	.DB "CP [Диск]:<ИФ откуда>"
	.DB " [Диск]:[ИФ куда] "
	.DB " - копировать файл", 0DH,0AH
	.DB "EXIT - выход в ОС", 0Dh,0Ah,"$"
UNDERC:	.DB "Функция в разработке", 0Dh,0Ah,"$"
;
BUF:	.EQU	(((($+0CDFh) / 010h) + 1) * 010h)	; буфер для FAT16
#include "FAT16.inc"
#include "IDE.inc"
;
;BUF:	.EQU	((($ / 010h) + 1) * 010h)		; начало буферов для FAT16
BUFF:	.EQU	EBUF16					; БУФ -- блок управления файлом СР/М, 32-36 байт
BufLD:	.EQU	((((BUFF + 36) / 0100h) + 1) * 0100h)	; Буфер для загрузки данных, выравнивание по 0ХХ00h, нужно >= 8000h + 11х255 байтов
;
EndProg:              ; метка конца программы - определение свободного места
;	.dw $-FS_RST
;	.dw BUF
;	.dw BufLD
	.END
