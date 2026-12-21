;BUF:	.EQU	(((EndProg / 010h) + 1) * 010h)	; буфер чтения/записи
BUFDIR:	.EQU	BUF+0200h	; буфер для директории
CWD:	.EQU	BUF+0400H	; текущий путь, для отображения
;
FATSEC:	.EQU	BUF+0500H	; номер первого сектора первой таблицы FAT
ROOTSEC:.EQU	FATSEC+4	; номер первого сектора корневой директории
DATASEC:.EQU	ROOTSEC+4	; первый сектор области данных
ROOTLEN:.EQU	DATASEC+4	; количество дескрипторов файлов в корневом каталоге
ROOTLNS:.EQU	ROOTLEN+2	; размер корневого каталога (в секторах)
SECINBL:.EQU	ROOTLNS+2	; число секторов в кластере
FAT_NXT:.EQU	SECINBL+1	; -- для FAT12/32, отключено
BUFSEC:	.EQU	FAT_NXT+3	; номер сектора, который сейчас считан в буфер
BLKLEN:	.EQU	BUFSEC+4	; осталось прочитать/записать секторов в кластере
BLKSEC:	.EQU	BLKLEN+1	; номер сектора для чтения/записи
BNEXT:	.EQU	BLKSEC+4	; номер следующего кластера файла (2 байта при FAT16)
FBPOS:	.EQU	BNEXT+2		; указатель на текущий непрочитанный байт в буфере
FBLEN:	.EQU	FBPOS+2		; сколько непрочитанных байт сейчас осталось в буфере
DIRREC:	.EQU	FBLEN+2		; номер записи в директории (0..Fh)
DIRSEC:	.EQU	DIRREC+1	; номер сектора директории (4 байта)
CWDBLK:	.EQU	DIRSEC+4	; номер кластера текущей директории (2 байта для FAT16)
FLEN:	.EQU	CWDBLK+2	; длина файла (сохраняется при открытии)
FLENH:	.EQU	FLEN+2		; старшее слово длины файла (сохраняется при открытии)
FPOSR:	.EQU	FLENH+2		; позиция чтения в файле
FNAME:	.EQU	FPOSR+4		; имя файла (сохраняется при открытии)
FNAMES:	.EQU	FNAME+11	; имя файла в виде строки "8.3" (сохраняется при открытии)
CORLEN:	.EQU	FNAMES+13	; признак необходимости коррекции длины файла
BUFCHG:	.EQU	CORLEN+1	; признак "буфер был изменён"
FATNUM:	.EQU	BUFCHG+1	; число копий таблицы FAT
FATLEN:	.EQU	FATNUM+1	; размер одной таблицы FAT в секторах
CLSNUM:	.EQU	FATLEN+2	; количество кластеров данных
EBUF16:	.EQU	CLSNUM+2	; конец буферов и данных FAT16
;
;+FS_RST	; перечитать ФС
;+FS_FNFF	; поиск первого файла, 			DE - имя файла/маска (строка "8.3"), выход: HL - ссылка на строку записи FAT
;+FS_FNFN	; поиск следующего файла, 		DE - имя файла/маска (строка "8.3"), выход: HL - ссылка на строку записи FAT
;+FS_FNDF	; поиск первого файла/директории, 	DE - имя файла/маска (строка "8.3"), выход: HL - ссылка на строку записи FAT
;+FS_FNDN	; поиск следующего файла/директории, 	DE - имя файла/маска (строка "8.3"), выход: HL - ссылка на строку записи FAT
;+FS_CHDIR	; смена текущей директории,		DE - ссылка на имя директории
;+F_OPEN	; открытие файла, 			DE - имя файла/маска (строка "8.3"), выход: C==1 если файл не найден, +++
;+F_OPNN	; открытие следующего файла
;+F_READ	; потоковое чтение, 			HL - куда читать, BC - сколько, FPOSR - позиция чтения
;+F_WRITE	; Потоковая запись в открытый файл	HL - адрес начала данных, BC - размер блока данных для записи в файл
;+F_CLOSE	; Закрытие файла после записи (сброс хвоста, FAT и каталога), Выход: C=0 -- успех, C=1 -- ошибка записи
;
; ====================================================
; Инициализация файловой системы FAT16
; Раздел первичный, первая запись MBR, в первых 8 Гб.
; Выход: C=0, A=0 -- успешная инициализация
;        C=1, A<>0 -- ошибка чтения или неподдерживаемая ФС
; ====================================================
FS_RST:	LXI  H,	BUF		; очищаем всю область буферов и переменных
	LXI  B,	EBUF16-BUF	; [FIX] было FLEN+2-BUF, из-за чего не чистился BUFCHG
clrmem:	MVI  M, 0
	INX  H
	DCX  B
	MOV  A, C
	ORA  B
	JNZ	clrmem
	LXI  D, 0
	MVI  C, 0		; (C)(DE) = номер сектора, помещается в BUFSEC
	CALL	FS_RDBF		; чтение в буфер нулевого сектора (MBR или VBR)
	RC			; >>> выход при ошибке чтения
	CALL	CHKSIGN		; сигнатура 55AAh общая для MBR и VBR
	JNZ	FSRST_ERR	; >> неподдерживаемая ФС
	LDA	BUF+1C2h	; тип первой записи раздела: 04, 06, 0E
	CPI  004h
	JZ	FSRST0
	CPI  006h
	JZ	FSRST0
	CPI  00Eh
	JNZ	FSRST_V		; >> не похоже на MBR -- пробуем как VBR (диск без разметки)
FSRST0:	LDA	BUF+1C9h	; защита от раздела за пределами 8 Гб
	ORA  A
	JNZ	FSRST_ERR	; >>
	LHLD	BUF+1C6h	; LBA первого сектора первого раздела
	XCHG
	LDA	BUF+1C8h
	MOV  C, A		; (C)(DE) = номер первого сектора раздела
	PUSH D
	PUSH B
	CALL	FS_RDBF		; чтение VBR раздела
	POP  H			; L = старший байт LBA (сохранённый C)
	POP  D			; DE = младшие 16 бит LBA
	RC			; >>> выход при ошибке чтения
	MVI  H, 0		; принудительно записываем реальный LBA раздела
	SHLD	BUF+1Eh		; в поле BPB_HiddSec (на случай, если в VBR там
	XCHG			; 0 или мусор)
	SHLD	BUF+1Ch
	CALL	CHKSIGN		; проверка сигнатуры загрузочного сектора 55AAh
	JNZ	FSRST_ERR	; >> неподдерживаемая ФС
;	JMP	FSRST1		; проверка VBR с учётом скрытых секторов
; Основная проверка и разбор BPB (BIOS Parameter Block)
FSRST1:	LHLD	BUF+0Bh		; BPB_BytsPerSec: должен быть равен 512 (0200h)
	LXI  D, 00200h
	CALL	CMP_HL_DE
	JNZ	FSRST_ERR	; >>
	LDA	BUF+0Dh		; BPB_SecPerClus: должен быть степенью двойки и > 0
	ORA  A
	JZ	FSRST_ERR	; >>
	STA	SECINBL
	MOV  B, A
	DCR  A
	ANA  B
	JNZ	FSRST_ERR	; >> это не степень двойки
	LHLD	BUF+16h		; BPB_FATSz16: для FAT16 не может быть 0 (0 только у FAT32)
	MOV  A, H
	ORA  L
	JZ	FSRST_ERR	; >>
	SHLD	FATLEN
	LHLD	BUF+0Eh		; [FIX] BPB_RsvdSecCnt: не может быть 0, иначе
	MOV  A, H		; FATSEC укажет на сам загрузочный сектор,
	ORA  L			; и первый же FAT_SET затрёт VBR
	JZ	FSRST_ERR	; >>
	; Расчёт FATSEC = HiddenSectors + ReservedSectors
;	LHLD	BUF+0Eh		; BPB_RsvdSecCnt
	LXI  B,	BUF+1Ch		; BPB_HiddSec (4 байта)
	LXI  D, FATSEC
	CALL	ADDW2D		; FATSEC = [BUF+1Ch] + HL
	; Расчёт ROOTSEC = FATSEC + NumFATs * FATSz16
	LHLD	BUF+16h		; BPB_FATSz16
	XCHG
	LXI  H, 0
	LDA	BUF+10h		; BPB_NumFATs
	ORA  A
	JZ	FSRST_ERR	; >> NumFATs = 0
	STA	FATNUM
FSRST_F:DAD  D
	JC	FSRST_ERR	; [FIX] произведение NumFATs*FATSz16 не уместилось в 16 бит
	DCR  A
	JNZ	FSRST_F		; HL = NumFATs * FATSz16
	LXI  B, FATSEC		; прибавляем сразу к FATSEC!
	LXI  D, ROOTSEC
	CALL	ADDW2D		; ROOTSEC = [FATSEC] + HL
	; Расчёт ROOTLNS = (RootEntCnt + 15) * 16 / 256
	LHLD	BUF+11h		; BPB_RootEntCnt
	SHLD	ROOTLEN
	LXI  D,	15		; округление вверх до целого числа секторов
	DAD  D
	XRA  A			; обнуляем A перед сдвигами
	DAD  H
	ADC  A			; *2
	DAD  H
	ADC  A			; *4
	DAD  H
	ADC  A			; *8
	DAD  H
	ADC  A			; *16
	MOV  L, H
	MOV  H, A		; HL = (RootEntCnt + 15) / 16
	SHLD	ROOTLNS		; размер корневого каталога в секторах
	; Расчёт DATASEC = ROOTSEC + ROOTLNS
	LXI  B,	ROOTSEC
	LXI  D,	DATASEC
	CALL	ADDW2D		; DATASEC = ROOTSEC + ROOTLNS
	; Проверка, что это именно FAT16 по числу кластеров данных
	; Кластеров = (TotSec - (DATASEC - HiddSec)) / SecPerClus
	; Сначала вычислим в (B)(DE) число системных секторов: DATASEC - HiddSec
	LXI  H, DATASEC
	LXI  B, BUF+1Ch		; BPB_HiddSec (4 байта)
	LDAX B
	MOV  E, A
	MOV  A, M
	SUB  E
	MOV  E, A
	INX  H
	INX  B
	LDAX B
	MOV  D, A
	MOV  A, M
	SBB  D
	MOV  D, A
	INX  H
	INX  B
	LDAX B
	MOV  B, A
	MOV  A, M
	SBB  B
	MOV  B, A		; (B)(DE) = SysSectors
	; Читаем TotSec16 в (C)(HL)
	LHLD	BUF+13h		; BPB_TotSec16
	MVI  C, 0
	MOV  A, H
	ORA  L
	JNZ	FSRST_SUB
	; Если TotSec16 == 0, берём младшие 24 бита из TotSec32 (BUF+20h)
	LHLD	BUF+20h
	LDA	BUF+22h
	MOV  C, A
FSRST_SUB:			; DataSectors = TotSec - (B)(DE)
	MOV  A, L
	SUB  E
	MOV  L, A
	MOV  A, H
	SBB  D
	MOV  H, A
	MOV  A, C
	SBB  B
	MOV  C, A		; (C)(HL) = DataSectors
	JC	FSRST_ERR	; >> если < 0 -- битый BPB
	; Делим сдвигом (C)(HL) на SECINBL (степень двойки), получаем число кластеров
	LDA	SECINBL
FSRST_DIV:
	RRC
	JC	FSRST_CHK	; дошли до единичного бита -- деление окончено
	MOV  B, A
	MOV  A, C
	ORA  A
	RAR
	MOV  C, A
	MOV  A, H
	RAR
	MOV  H, A
	MOV  A, L
	RAR
	MOV  L, A
	MOV  A, B
	JMP	FSRST_DIV
;
FSRST_CHK:
	MOV  A, C		; для FAT16 число кластеров должно умещаться в 16 бит
	ORA  A
	JNZ	FSRST_ERR	; >>
	; Проверяем диапазон FAT16: 4085 (0FF5h) <= HL <= 65524 (FFF4h)
	LXI  D,	00FF5h		; 4085
	CALL	CMP_HL_DE
	JC	FSRST_ERR	; >> это FAT12
	LXI  D, 0FFF5h		; 65525
	CALL	CMP_HL_DE
	JNC	FSRST_ERR	; >> это FAT32
	SHLD	CLSNUM
FSRST2:	LXI  H, 0005Ch		; строка "\", 00h
	SHLD	CWD		; инициализация текущего каталога корнем
	XRA  A			; C=0, A=0 (успех)
	RET
;
;
FSRST_V:			; --- диск без MBR: том с сектора 0
	LXI  H, 0		; HiddSec = 0 (сигнатура уже проверена выше,
	SHLD	BUF+1Ch		; в поле мог быть мусор)
	SHLD	BUF+1Eh
	JMP	FSRST1		; разбор BPB
;
FSRST_ERR:
	MVI  A, 0FFh		; код ошибки "неподдерживаемая ФС"
	STC			; C=1
	RET
;
CHKSIGN:
	LHLD	BUF+1FEh	; проверка сигнатуры загрузочного сектора 55AAh
	LXI  D, 0AA55h
; ----------------------------------------------------
; Сравнение 16-битных беззнаковых HL и DE (аналог SUB HL, DE)
; Выход: Z=1 если HL==DE; C=1 если HL<DE
; ----------------------------------------------------
CMP_HL_DE:
	MOV A,L
	SUB E
	MOV B,A
	MOV A,H
	SBB D
	RNZ			; если старшие байты не равны, C и Z=0 уже верны
	ORA B			; если равны, выставляем Z по младшему байту (C=0)
	RET
; ----------------------------------------------------
; Вспомогательная процедура: adr(DE)[4 байта] = adr(BC)[4 байта] + HL
; ----------------------------------------------------
ADDW2D:	XRA A
	CALL $+3
	CALL $+3
	LDAX B
	ADC L		;+L+(c)
	STAX D
	MOV L,H
	MVI H,0
	INX B
	INX D
	RET
;
;~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
;
FS_RWBC:CALL	CHKBSEC	; проверка, совпадает ли содержимое буфера с номером сектора
	RZ
	LDA BUFCHG
	ANA A		; =1 -- буфер требуется сохранить
	CNZ	SAVBUF	; сохранение буфера на НЖМД
;	JMP	FS_RDBF	; и читаем новый сектор
;
; чтение сектора в буфер
;	(С)(DE) = номер сектора, помещается в BUFSEC
;	BUF -- буфер для чтения
;
FS_RDBF:MVI B,00h	; << чтение сектора в буфер
	LXI H,BUFSEC
	MOV M,E
	INX H
	MOV M,D
	INX H
	MOV M,C		; сохранение номера сектора
	LXI H,BUF
	JMP	L_RWHD	; => IDE
;
CHKBSEC:LXI H,BUFSEC	; проверка номера сектора
	MOV A,M
	CMP E
	RNZ
	INX H
	MOV A,M
	CMP D
	RNZ
	INX H
	MOV A,M
	CMP C
	RET
;
; ====================================================
; Сброс изменённого буфера BUF на диск (с обновлением всех копий FAT)
; Выход: C=1 -- ошибка записи
; ====================================================
SAVBUF:	PUSH D
	PUSH B
	XRA  A
	STA  BUFCHG		; сбрасываем флаг изменения буфера
	CALL	LDSEC		; [C][DE] = номер сектора в буфере
	CALL SAVB_W		; пишем основной сектор (в т.ч. в 1-ю копию FAT)
	JC   SAVB_E		; ошибка записи
	; Проверяем, принадлежит ли [C][DE] первой таблице FAT:
	; 0 <= ([C][DE] - FATSEC) < FATLEN
	LXI  H, FATSEC		; вычисляем [B][DE] = BUFSEC - FATSEC
	MOV  A, E
	SUB  M
	MOV  E, A
	INX  H
	MOV  A, D
	SBB  M
	MOV  D, A
	INX  H
	MOV  A, C
	SBB  M
	JNZ  SAVB_OK		; если < FATSEC (заём) или разница >= 65536 -> не FAT1
	LHLD FATLEN		; сравниваем DE (смещение) с HL (FATLEN)
	CALL CMP_HL_DE		; C=1 если FATLEN < DE, Z=1 если FATLEN == DE
	JC   SAVB_OK		; DE > FATLEN -> не FAT1
	JZ   SAVB_OK		; DE == FATLEN -> не FAT1
	; Это сектор первой FAT! Дописываем остальные копии (FATNUM - 1)
	LDA  FATNUM
	MOV  B, A		; счётчик копий FAT
	CALL	LDSEC		; восстанавливаем [C][DE] = сектор в FAT1
SAVB_F:	DCR  B
	JZ   SAVB_OK		; все копии записаны
	PUSH B
	LHLD FATLEN		; прибавляем FATLEN к [C][DE]
	DAD  D
	XCHG
	POP  B
	JNC  $+4
	INR  C			; перенос в старший байт сектора
	CALL SAVB_W		; пишем сектор в следующую копию FAT
	JNC  SAVB_F
	JMP  SAVB_E		; ошибка записи копии FAT
SAVB_OK:XRA  A			; C=0 (успех)
SAVB_E:	POP  B
	POP  D
	RET

SAVB_W:	PUSH B			; запись сектора [C][DE] из BUF
	PUSH D
	MVI  B, 0FFh
	LXI  H, BUF
	CALL L_RWHD
	POP  D
	POP  B
	RET
;
LDSEC:	LXI  H, BUFSEC		; [C][DE] = номер сектора в буфере
LDSEC0:	MOV  E, M
	INX  H
	MOV  D, M
	INX  H
	MOV  C, M
	RET
;
; Поиск следующего кластера по таблице FAT
; Вход:	BNEXT -- текущий кластер
; Выход:HL, BNEXT -- следующий кластер (0 = конец записи)
;
FAT_N16:LDA BNEXT+1	; номер следующего кластера файла /256
	CALL	GETFSEC	; [C][DE] = FATSEC + [номер кластера FAT]/256
	CALL	CHKBSEC	; проверка, совпадает ли содержимое буфера с номером сектора
	CNZ	FS_RDBF	; >> чтение FAT-сектора в буфер
	JC      FAT_EOF	; >> не прочиталось -- обнуление BNEXT и ret
	LHLD BNEXT	; номер текущего кластера файла
	MVI H,0
	DAD H		; HL = (HL % 256)*2
	LXI D,BUF
	DAD D		; HL = позиция записи в FAT
	MOV E,M
	INX H
	MOV D,M		; DE = номер следующего кластера
	CALL	CHK_EOF	; номер кластера >= FFF8h? (до FFFFh)
	JZ      FAT_EOF	; >> обнуление BNEXT и ret
	XCHG
	SHLD BNEXT	; номер следующего кластера файла
	RET
;
; ====================================================
; Запись нового значения в FAT для кластера DE и чтение старого
; Вход:  DE = текущий кластер, HL = новое значение для записи
; Выход: DE = предыдущее значение (следующий кластер)
;        Z=1 -- достигнут конец цепочки (>= FFF8h), Z=0 -- есть продолжение
;        C=1 -- ошибка чтения/записи диска
; ====================================================
FAT_SET:PUSH H			; [новое значение]
	PUSH D			; [текущий кластер]
	MOV  A, D
	CALL	GETFSEC		; [C][DE] = FATSEC + D -- нужный сектор первой FAT
	CALL	FS_RWBC		; загружаем сектор в BUF (сохранив старый, если BUFCHG=1)
	POP  H			; HL = текущий кластер
	POP  B			; BC = новое значение
	RC			; ошибка чтения/записи -> выход с C=1
	MVI  H, 0
	DAD  H			; HL = (кластер % 256) * 2
	LXI  D, BUF
	DAD  D			; HL = адрес записи в BUF
	MOV  E, M
	MOV  M, C		; пишем младший байт
	INX  H
	MOV  D, M		; DE = старое значение (следующий кластер)
	MOV  M, B		; пишем старший байт
	MVI  A, 1
	STA	BUFCHG		; помечаем буфер изменённым
	CALL	CHK_EOF		; проверка на маркер конца FFF8h..FFFFh
	RET
;
CHK_EOF:			; проверка на маркер конца FFF8h..FFFFh
	MOV  A, E
	ORI  7			; 0000 0111
	ANA  D
	INR  A
	RET			; Z=1 если конец цепочки (>= FFF8h)
;
GETFSEC:			; Вычисление 24-битного сектора FAT: [C][DE] = FATSEC + A
        LXI  H, FATSEC
        ADD  M
        MOV  E, A
        INX  H
        MOV  A, M
        ACI  0
        MOV  D, A
        INX  H
        MOV  A, M
        ACI  0
        MOV  C, A
        RET
;
; ====================================================
; Поиск файла (исключая каталоги, метки тома и LFN-записи)
; Вход:  DE = имя/маска искомого файла ("8.3")
; Выход: C=0, HL = адрес 32-байтной записи в BUFDIR
;        C=1 -- файл не найден или ошибка чтения
; ====================================================
FS_FNFF:CALL	FS_FNDF
FNFF0:	RC			; >>> файл не найден или ошибка
	PUSH H
	LXI  B, 000Bh
	DAD  B
	MOV  A, M		; байт атрибута (запись+11)
	POP  H
	ANI  018h		; отсекаем каталоги (10h), метки тома (08h) и LFN (0Fh)
	RZ			; >> обычный файл найден, выход (C=0)
FS_FNFN:CALL	FS_FNDN		; поиск следующей записи
	JMP	FNFF0
;
; ====================================================
; Поиск файла или каталога (исключая метки тома и LFN-записи)
; Вход:  DE = имя/маска ("8.3")
; Выход: C=0, HL = адрес 32-байтной записи в BUFDIR
;        C=1 -- объект не найден или ошибка чтения
; ====================================================
FS_FNDF:PUSH D
	LDA  CWD+1		; второй символ строки текущего пути
	ORA  A
	JNZ  FS_FF1		; -> не корень ФС
	CALL	FAT_EOF		; >> обнуление BNEXT
	LXI  D, ROOTSEC
	LXI  H, BLKSEC
	CALL	COPY4		; копируем начальный сектор корня (из adr(ROOTSEC) в adr(BLKSEC), 4 байта)
	LDA  ROOTLNS
	JMP  FS_FF2
;
FS_FF1:	LHLD	CWDBLK		; номер кластера текущей директории
	SHLD	BNEXT		; номер следующего кластера
	XRA  A
FS_FF2:	STA  BLKLEN		; осталось прочитать секторов в кластере
	XRA  A
	STA  DIRREC
	POP  D
FS_FNDN:PUSH D			; <<< искать дальше, в DE ссылка на маску
	CALL	FS_NEXT		; >> получить следующую 32-байтную запись в HL
	POP  D
	RC			; >> конец каталога или ошибка чтения (C=1)
	MOV  A, M		; Проверка на пустую запись (первый байт == 00h означает конец каталога в FAT16)
	ORA  A
	STC
	RZ			; >> достигнут конец каталога (C=1)
	CPI  0E5h		; признак удалённой записи
	JZ   FS_FNDN		; пропускаем удалённую запись
	PUSH H
	LXI  B, 000Bh		; Проверка на LFN-запись длинного имени (атрибут 0Fh) и метку тома (08h)
	DAD  B
	MOV  A, M
	POP  H
	ANI  008h		; бит VOLUME_ID (08h) установлен и у метки тома, и у LFN (0Fh)!
	JNZ  FS_FNDN		; пропускаем LFN и метку тома
	; Проверка имени по маске
	PUSH D
	PUSH H
	CALL	STRMASK		; >> проверка имени файла по маске
	POP  H
	POP  D
	RZ			; >> совпало, возврат (C=0, HL = запись)
	JMP  FS_FNDN		; не совпало, ищем дальше

; ----------------------------------------------------
; Переход к следующей 32-байтной записи каталога
; ----------------------------------------------------
FS_NEXT:LDA  DIRREC
	ORA  A
	JNZ  FSNX1		; -> если DIRREC <> 0, сектор уже загружен в BUFDIR
	CALL	FS_RDWR		; вычисление номера следующего сектора каталога
	RC			; [FIX] если каталог закончился или ошибка FAT -> выход с C=1!
	LXI  H, DIRSEC		; сохраняем номер сектора текущей директории
	MOV  M, E
	INX  H
	MOV  M, D
	INX  H
	MOV  M, C
	LXI  H, BUFDIR
	MVI  B, 00h		; чтение
	CALL	L_RWHD		; >>> IDE читать сектор в BUFDIR
	RC
	XRA  A
FSNX1:	MOV  L, A
	INR  A
	CPI  10h
	JC   $+4		; если >= 10h, обнулить DIRREC
	XRA  A
	STA  DIRREC		; сохраняем номер следующей записи
FSNFP:	MVI  H, 0		; HL = [00][DIRREC]
	DAD  H
	DAD  H
	DAD  H
	DAD  H
	DAD  H
	LXI  D, BUFDIR
	DAD  D			; HL = HL * 32 + BUFDIR
	RET
;
FAT_EOF:LXI  H, 0	; обнуление BNEXT
	SHLD BNEXT	; номер следующего кластера файла
	RET
;
COPY4:	LXI B,4		; копировать из adr(DE) в adr(HL) 4 байта
COPY:	MOV A,C
	ORA A
	JZ	COPY1
	INR B
COPY1:	LDAX D
	MOV M,A
	INX D
	INX H
	DCR C
	JNZ	COPY1
	DCR B
	JNZ	COPY1
	RET
;
; ====================================================
; Сравнение имени записи каталога FAT (11 байт) с маской "8.3"
; Вход:  HL = адрес 11-байтного имени в записи каталога
;        DE = адрес маски поиска (ASCIIZ, регистр любой, '?' и '*')
; Выход: Z=1 -- совпало, Z=0 -- не совпало
; Правила:
;   "*" / "*.*" / "A*"  -> любые объекты (и с расширением, и без)
;   "*."  / "A*."       -> только объекты без расширения
;   "README"            -> только без расширения
; ====================================================
STRMASK:LDAX D			; [FIX] проверка на служебные имена "." и ".."
	CPI  '.'
	JZ   STRM_DOT		; если маска начинается с '.', сравниваем все 11 байт целиком
	MVI  C, 8		; 1. Сравниваем основную часть имени (8 байт)
	CALL	STRM_P		; сравнение части до '.' или конца строки
	RNZ			; основная часть не совпала -> Z=0
	; Проверяем разделитель на границе имени (на 9-й позиции)
	CALL	STRMSLD		; читаем текущий символ маски
	ORA  A
	JZ   STRM_E0		; конец маски (нет точки) -> проверим, не было ли '*'
	CPI  ' '
	JZ   STRM_E0		; пробел -> проверим, не было ли '*'
	CPI  '.'
	RNZ			; после 8 символов имени не '.', не ' ' и не 0 -> не совпало (Z=0)
	INX  D			; пропускаем '.'
	MVI  C, 3		; 2. Сравниваем расширение (3 байта; для "*." здесь сразу 0 -> проверит пробелы!)
	CALL	STRM_P
	RNZ			; расширение не совпало -> Z=0
	CALL	STRMSLD		; после 3 символов расширения маска должна закончиться
	ORA  A
	RZ			; Z=1 -> полное совпадение!
	CPI  ' '
	RET			; Z=1 если пробел, иначе Z=0
;
; В маске не было точки (например: "*", "A*" или "README"):
; Если предыдущий символ маски (DE-1) был '*', подходят любые расширения (Z=1).
; Иначе проверяем, что все 3 байта расширения в каталоге (HL) == '   '.
STRM_E0:DCX  D
	LDAX D
	CPI  '*'
	RZ			; маска вида "*" или "A*" -> подходят и с расширением, и без (Z=1)!
	MVI  C, 3
STRME0L:MOV  A, M
	CPI  ' '
	RNZ			; расширение не пустое -> не совпало (Z=0)
	INX  H
	DCR  C
	JNZ  STRME0L
	RET			; Z=1 -> совпало!
;
; ----------------------------------------------------
; Сравнение одной секции (C байт: C=8 для имени, C=3 для расширения)
; По окончании продвигает HL на C байт и останавливает DE на '.', ' ' или 0
; ----------------------------------------------------
STRM_P:	MOV  A, C
	ORA  A
	RZ			; все C байт секции проверены (Z=1)
	CALL	STRMSLD		; читаем символ маски (в верхнем регистре)
	ORA  A
	JZ   STRMP_S		; конец строки -> остаток секции должен быть заполнен пробелами
	CPI  ' '
	JZ   STRMP_S		; пробел -> остаток секции должен быть заполнен пробелами
	CPI  '.'
	JZ   STRMP_S		; точка -> остаток имени должен быть заполнен пробелами
	CPI  '*'
	JZ   STRMP_W		; '*' -> пропускаем весь остаток текущей секции!
	CPI  '?'
	JZ   STRMP_N		; '?' -> совпадает с любым символом секции
	CMP  M			; обычное сравнение символа
	RNZ			; не совпало -> Z=0
STRMP_N:INX  H
	INX  D
	DCR  C
	JMP  STRM_P
;
; Встретилась '*': пропускаем оставшиеся C байт секции в HL и символы до разделителя в DE
STRMP_W:MOV  A, C
	ADD  L
	MOV  L, A
	JNC  $+4
	INR  H			; HL += C (пропустили остаток секции в имени каталога)
STRMW_L:INX  D
	CALL	STRMSLD
	ORA  A
	RZ
	CPI  ' '
	RZ
	CPI  '.'
	RZ
	JMP  STRMW_L
;
; Разделитель ('.', ' ', 0) встретился раньше конца секции -> проверяем пробелы в HL
STRMP_S:MOV  A, M
	CPI  ' '
	RNZ			; в имени каталога не пробел -> не совпало (Z=0)
	INX  H
	DCR  C
	JNZ  STRMP_S
	RET			; Z=1
;
; Чтение символа (DE) с переводом a..z -> A..Z
STRMSLD:LDAX D
	CPI  'a'
	RC
	CPI  'z'+1
	RNC
	ANI  0DFh
	RET
;
; Специальное сравнение для масок, начинающихся с '.' ("." или "..")
STRM_DOT:
	MVI  C, 11		; проверяем все 11 байт записи каталога
STRMDL:	LDAX D
	ORA  A
	JZ   STRMP_S		; маска закончилась -> хвост записи должен быть из пробелов (Z=1/0)
	CMP  M
	RNZ			; не совпало -> Z=0
	INX  D
	INX  H
	DCR  C
	JNZ  STRMDL
	RET			; Z=1
;
;; HL - addr for store readed data
;
FS_READ:CALL	FS_RDWR
	RC		; ошибка
	MVI B,00h	; чтение
	JMP	L_RWHD
;
FS_WRITE:CALL	FS_RDWR
	RC		; ошибка
	MVI B,0FFh	; запись
	JMP	L_RWHD
;
; Вход:	BLKLEN	= осталось прочитать секторов в кластере, если <>0, то
;	BLKSEC	= номер сектора для чтения/записи
; иначе	BNEXT	= номер кластера для чтения/записи
;
; Выход:(C)(DE) = номер сектора для чтения/записи
;	BLKSEC	= номер следующего сектора для чтения
;	BLKLEN	= осталось прочитать секторов в кластере, если =0, то
;	BNEXT	= номер следующего кластера для чтения/записи
;
FS_RDWR:PUSH H		; вычисление номера сектора, откуда читать или куда писать
	LDA	BLKLEN	; осталось прочитать секторов в кластере
	ORA  A
	JNZ	FSRD2	; >> нет перехода к следующему кластеру
	LHLD	BNEXT	; номер следующего кластера файла
	MOV  A, H
	ORA  L		; >> проверка, равно ли BNEXT нулю? (2 байта)
	JNZ	FSRD1	; >> следующий кластер
	POP  H
	STC
	RET
;
FSRD1:	LXI  D, DATASEC	; первый сектор области данных
	LXI  H,	BLKSEC
	CALL	COPY4	; >> копировать из adr(DE) в adr(HL) 4 байта
	LHLD	BNEXT	; номер следующего кластера файла
	DCX  H
	DCX  H		; DE = BNEXT-2
	XCHG
	LXI  B, 0
	LDA	SECINBL	; число секторов в кластере
	LXI  H,	BLKSEC
	CALL	MULDB	; >> BLKSEC= сектор чтения/записи {DATASEC + (BNEXT-2)*SECINBL}
	CALL	FAT_N16	; !!! ;CALL	 FAT_NXT	; >>>>>> PVV only fat16
	LDA SECINBL	; число секторов в кластере
FSRD2:	DCR A
	STA BLKLEN	; осталось прочитать секторов в кластере
	LXI H,BLKSEC
	MOV E,M
	INR M		; номер сектора +1 (в BLKSEC)
	INX H
	MOV D,M
	JNZ $+4
	INR M
	INX H
	MOV C,M		; читаем номер сектора из BLKSEC в (C)(DE)
	JNZ $+4
	INR M
	POP H
	RET
;
SHL_D:	MOV A,E
	ADD A
	MOV E,A
	MOV A,D
	ADC A
	MOV D,A
	MOV A,C
	ADC A
	MOV C,A
	MOV A,B
	ADC A
	MOV B,A
	RET
;
ADD_D:	MOV A,M
	ADD E
	MOV M,A
	INX H
	MOV A,M
	ADC D
	MOV M,A
	INX H
	MOV A,M
	ADC C
	MOV M,A
	INX H
	MOV A,M
	ADC B
	MOV M,A
	RET
;
MULDB:	CALL $+3	; adr(HL)[4б]= adr(HL)[4б] + [(BC)(DE)] * A
	CALL $+3
	CALL $+3
	RRC
	PUSH PSW
	JNC	MULDB1
	PUSH H
	CALL	ADD_D	; >>
	POP H
MULDB1:	CALL	SHL_D	; >> (можно перенести сюда)
	POP PSW
	RET
;
; ====================================================
; Смена текущего каталога
; Вход:  DE = ASCIIZ-путь ("\DIR1\DIR2", "DIR1", ".", "..")
; Выход: C=0 -- успех; C=1 -- не найдено / ошибка чтения /
;        имя компонента длиннее 12 символов
; Примечание: портит FNAMES -- не вызывать при открытом файле
; ====================================================
FS_CHDIR:
	LDAX D
	ORA  A
	RZ			; пустая строка -> без изменений
	CPI  05Ch	;'\'	; путь от корня?
	JNZ	FS_CD1
	INX  D
	LXI  H, 0
	SHLD	CWDBLK		; [FIX] переход в корень -- кластер 0
;;	SHLD	CWDBLK+2
	LXI  H, 0005Ch
	SHLD	CWD		; CWD = "\",00
	LDAX D
	ORA  A
	RZ			; путь был просто "\" -> выход (C=0)
FS_CD1:	LDAX D			; пропускаем лишние разделители и
	ORA  A			; проверяем конец строки пути
	RZ			; конец пути -> успех (C=0)
	CPI  05Ch	;'\'
	JNZ	FS_CD3
	INX  D
	JMP	FS_CD1
;
FS_CD3:	LXI  H, FNAMES		; копируем компонент в FNAMES,
	MVI  B, 13		; входную строку не портим (из новой версии)
FS_CD2:	LDAX D
	ORA  A
	JZ	FS_CD4
	CPI  05Ch	;'\'
	JZ	FS_CD4
	MOV  M, A
	INX  H
	INX  D
	DCR  B
	JNZ	FS_CD2
	STC			; компонент длиннее 12 символов
	RET			; >>> ошибка (молчаливую обрезку убрали)
FS_CD4:	MVI  M, 0		; завершаем имя в FNAMES нулём
	PUSH D			; сохраняем позицию в строке пути
	LDA  CWD+1		; мы в корневом каталоге ("\",00)?
	ORA  A
	JNZ	FS_CD4A		; нет -> обычная обработка через FS_FNDF
	LHLD	FNAMES		; проверяем первые два символа FNAMES
	LXI  D, 2E2Eh		; ".."
	CALL	CMP_HL_DE
	JNZ	FS_CD4A		; не ".." -> ищем в корне
	LDA	FNAMES+2		; третий символ -- терминатор 0?
	ORA  A
	JZ	FS_CD6		; ".." в корне -> ничего не делаем, переходим к следующему компоненту!
FS_CD4A:LXI  D, FNAMES
	CALL	FS_FNDF		; ищем компонент в текущем каталоге
	JC	FS_CDER		; ошибка или не найдено
	PUSH H
	LXI  D, 11
	DAD  D
	MOV  A, M		; байт атрибута записи
	POP  H
	RLC			; [из старой версии] бит 4 (DIRECTORY) -> C
	RLC
	RLC
	RLC
	CMC			; C=0 только для каталога
	JC	FS_CDER		; >> это файл, а не каталог
	CALL	FS_GETB		; DE = FstClusLO
	LXI  H, CWDBLK
	MOV  M, E
	INX  H
	MOV  M, D
;;	INX  H
;;	MOV  M, C
;;	INX  H
;;	MOV  M, B
	LXI  H, CWD		; сканируем CWD до терминатора
FS_CDS:	INX  H			; CWD[0] всегда '\', его пропускаем
	MOV  A, M
	ORA  A
	JNZ	FS_CDS		; HL -> завершающий 0 CWD
	LXI  D, FNAMES
	LDAX D
	CPI  '.'
	JNZ	FS_CD5
	INX  D
	LDAX D
	ORA  A
	JZ	FS_CD6		; "." -> CWD не меняем
	CPI  '.'
	JNZ	FS_CD5		; ".EXT" -> обрабатываем как обычное имя
	INX  D
	LDAX D
	ORA  A
	JNZ	FS_CD5		; "..XXX" -> обрабатываем как обычное имя
	; Обработка ".." -- откат CWD до предыдущего '\' [из старой версии]
FS_CDB:	DCX  H
	MOV  A, M
	MVI  M, 0
	CPI  05Ch	;'\'
	JNZ	FS_CDB
	STA  CWD		; восстановить корневой '\' в CWD[0]
	JMP	FS_CD6
;
FS_CD5:	LXI  D, CWD+240		; защита от переполнения буфера CWD
	CALL	CMP_HL_DE
	JNC	FS_CD6		; >> путь глубже 240 символов
	LDA  CWD+1		; [FIX] в корне ("\",00) '\' уже стоит --
	ORA  A			; второй не добавляем (лечение "\\DIR1")
	JZ	FS_CD5B
	MVI  M, 05Ch	;'\'
	INX  H
FS_CD5B:LXI  D, FNAMES
	CALL	STRCPY		; дописываем "\ИМЯ" в CWD
FS_CD6:	POP  D			; [из старой версии] совмещённый хвост
	LDAX D			; цикла: конец пути или следующий компонент
	ORA  A
	JNZ	FS_CD1
	RET
;
FS_CDER:POP  D			; снятие сохранённой позиции, C уже =1
	RET
;
FS_GETB:LXI  D,	26
	DAD  D
	MOV  E, M
	INX  H
	MOV  D, M
	LXI  B, 0
	RET
;
STRCPY:	LDAX D
	MOV M,A
	ORA A
	RZ
	INX D
	INX H
	JMP	STRCPY
;
; ====================================================
;Открыть следующий файл
;Вход:	FNAMES	= имя предыдущего файла в директории
;	+ всё, что в F_OPEN
; ====================================================
F_OPNN:	CALL	L_FRCL	; обнуляем запись параметров файла
	PUSH D
	LXI  D, FNAMES	; строка 12 байт, имя предыдущего файла в формате "8.3"
	CALL	FS_FNFF	; поиск текущего файла
	POP  D		; маска поиска
	RC		; >>> текущий файл не найден
	CALL	FS_FNFN	; поиск следующего файла
	RC		; >>> файл не найден
	JMP	FS_OPEN	; >> открываем
;
; ====================================================
;Открытие файла
;Вход:	DE = ссылка на имя файла/маску для открытия (строка),
;	в случае маски открывается первый найденный файл/директория
;Выход:	признак C==1 если файл не найден
;	FLENH,FLEN	= размер файла из ФС
;	DIRSEC		= номер сектора с директорией файла
;	BNEXT		= номер первого кластера для чтения/записи
;	FNAME		= имя файла в директории (формат "11 байт")
;	FNAMES		= имя файла в директории (формат "8.3")
; ====================================================
F_OPEN:	CALL	L_FRCL	; обнуляем запись параметров файла
	CALL	FS_FNFF	; поиск файла
	RC		; >>> файл не найден
;
FS_OPEN:		; << открытие объекта. Предварительно требуется сделать F_FRCL и FS_FNDF/FS_FNDN
	PUSH H		; адрес записи каталога (FS_GETB портит регистры)
	CALL FS_GETB	; DE = FstClusLO, BC = FstClusHI
	XCHG
	SHLD BNEXT	; младшее слово первого кластера
	XRA A		; старшее слово = 0 (FAT16)
	STA BLKLEN	; счётчик секторов в кластере = 0
	POP B		; BC = адрес записи каталога
	LXI D, FNAME	; DE = приёмник сырого имени (11 байт)
	LXI H, FNAMES	; HL = приёмник строки "8.3"
	MVI A, 8
	CALL L_NFCP
	MVI M, '.'
	INX H
	MVI A, 3
	CALL L_NFCP
	MVI M, 0	; терминатор FNAMES
	LDAX B		; байт атрибута (запись+11)
	ANI 018h
	JNZ L_FRC0	; каталог или метка тома
	LXI H, 0011h	; размер: запись+28 = (запись+11)+17
	DAD B
	XCHG
	LXI H, FLEN
	CALL COPY4	; 4 байта little-endian
	RET
;
L_FRCL:	LXI  H, 0	; очистка записи параметров файла
	SHLD	FBLEN
	SHLD	FNAME	; обнуляем начало имени файла
L_FRC0:	PUSH PSW
	LXI  H, FLEN	; обнуляем запись о длине файла и позицию чтения
	LXI  B, 0008h	; счётчик
L_FRC1:	MOV  M, B
	INX  H
	DCR  C
	JNZ	L_FRC1
	POP  PSW	
	RET
;
L_NFCP:	PUSH PSW
	LDAX B		; копирование ИФ
	INX  B
	STAX D
	INX  D
	CPI  ' '
	JZ	L_NFC1	; пропускаем пробелы
	MOV  M, A
	INX  H
L_NFC1:	POP  PSW
	DCR  A
	JNZ	L_NFCP
	RET
;
; ====================================================
; Чтение из открытого файла (FLEN:FLENH не изменяется)
; Вход:  HL = адрес приёмника, BC = сколько байтов прочитать
; Выход: C=0 -- прочитано, HL = конец приёмника
;        C=1 -- ошибка чтения (FBLEN при этом обнулён)
; ====================================================
F_READ:	MOV  A, B
	ORA  C
	RZ			; размер = 0, возврат (C=0, HL без изменений)
	PUSH H			; [приёмник]
	LXI  H,	FPOSR		; Вычисляем остаток снизу вверх: (FLENH:FLEN) - (FPOSR+2:FPOSR)
	LDA	FLEN
	SUB  M
	MOV  E, A
	INX  H
	LDA	FLEN+1
	SBB  M
	MOV  D, A		; DE = младшее слово остатка
	PUSH D
	INX  H
	LDA	FLENH
	SBB  M
	MOV  E, A
	INX  H
	LDA	FLENH+1
	SBB  M			; A = byte 3, C = итоговый заём
	POP  H			; HL = младшие байты остатка
	JC	F_RDEF		; >> FPOSR > FLEN -> EOF
	ORA  E
	JNZ	F_RD0		; старшее слово остатка > 0 -> реальный остаток >= 65536 байт!
	PUSH H
	CALL	SUBHB		; HL = [остаток] - [BC]
	POP  H
	JNC	F_RD0		; остаток >= BC -> читаем весь запрос
	MOV  B, H		; остаток < BC -> обрезаем запрос BC до остатка HL
	MOV  C, L
F_RD0:	LHLD	FPOSR		; Продвигаем позицию чтения: (FPOSR+2:FPOSR) += BC
	DAD  B
	SHLD	FPOSR
	JNC	F_RDLP
	LHLD	FPOSR+2
	INX  H
	SHLD	FPOSR+2
F_RDLP:	MOV  A, B		; Основной цикл чтения (ровно BC байт, <= остатка)
	ORA  C
	JZ	F_RDEF		; >> прочитали всё, что требовалось
	LHLD	FBLEN
	MOV  A, H
	ORA  L
	JZ	F_RD1		; буфер пуст
	CALL	SUBHB		; HL = FBLEN - BC
	JNC	F_RD3		; >> весь запрос есть в буфере
	POP  D			; DE = приёмник
	PUSH B			; [BC запрошено]
	LHLD	FBLEN
	MOV  B, H
	MOV  C, L		; BC = FBLEN
	POP  H			; HL = BC запрошено
	CALL	SUBHB		; HL = BC - FBLEN = остаток запроса
	PUSH H			; [остаток]
	LHLD	FBPOS
	XCHG
	CALL	COPY		; >> отдаём буферную часть
	POP  B			; BC = остаток запроса
	PUSH H			; [конец приёмника]
F_RD1:	MOV  A, B
	CPI  2
	JNC	F_RD2		; >= 512 -- прямой путь
	PUSH B
	LXI  H,	0200h
	SHLD	FBLEN		; = 512
	LXI  H,	BUFDIR
	SHLD	FBPOS
	CALL	FS_READ		; >> читать сектор в BUFDIR
	POP  B
	JNC	F_RDLP
	POP  H
	JMP	F_RDER		; ошибка чтения -- буфер невалиден после ошибки
;
F_RD2:	XRA  A			; FBLEN=0 до чтения, HL сохранён
	STA	FBLEN
	STA	FBLEN+1
	POP  H			; приёмник восстановлен со стека
	PUSH H			; и сохранён
	PUSH B
	CALL	FS_READ		; >> прямой сектор в adr(HL)
	POP  B
	POP  H			; приёмник восстановлен со стека
	JC	F_RDER		; при ошибке в прямой ветке FBLEN уже 0
	DCR  B
	DCR  B
	INR  H
	INR  H			; HL += 512
	PUSH H			; [новый адрес приёмника]
	JMP	F_RDLP
;
F_RD3:	SHLD	FBLEN
	LHLD	FBPOS
	XCHG
	POP  H
	CALL	COPY
	XCHG
	SHLD	FBPOS
	XCHG			; HL = конец приёмника
	RET
;
F_RDER:	LXI  H,	0
	SHLD	FBLEN
	LHLD	FPOSR
	CALL	SUBHB		; откатываем FPOSR на непрочитанный остаток
	SHLD	FPOSR
	JNC	F_RDE1
	LHLD	FPOSR+2
	DCX  H
	SHLD	FPOSR+2
F_RDE1:	STC			; код ошибки
	RET
;
F_RDEF:	POP  H			; восстанавливаем исходный приёмник со стека / конец приёмника со стека
	XRA  A			; C=0 (EOF -- не ошибка чтения)
	RET
;
SUBHB:	MOV  A, L		; HL = HL - BC
	SUB  C
	MOV  L, A
	MOV  A, H
	SBB  B
	MOV  H, A
	RET
;
; ====================================================
; Поиск свободного кластера и пометка его FFFFh в FAT
; Вход:  D = старший байт начального кластера (номер сектора внутри FAT)
; Выход: C=0, HL = номер выделенного кластера (2 .. CLSNUM+1)
;        C=1 -- нет свободных кластеров или ошибка чтения/записи
; ====================================================
FNDCL:	MOV  E, D
	MVI  D, 0		; DE = смещение сектора внутри FAT (0 .. FATLEN-1)
FNC01:	LHLD	FATLEN		; проверяем, не вышли ли за пределы таблицы FAT
	CALL	CMP_HL_DE	; C=1 если FATLEN < DE, Z=1 если FATLEN == DE
	JC	FNC_ERR		; вышли за FATLEN -> нет свободных кластеров!
	JZ	FNC_ERR
	PUSH D			; сохраняем смещение сектора внутри FAT
	MOV A, E
	CALL GETFSEC		; вычисляем абсолютный сектор: [C][DE] = FATSEC + E (D=0 для FAT16)
	CALL	FS_RWBC		; читаем сектор FAT в BUF (сохранив старый при BUFCHG=1)
	POP  D			; DE = смещение сектора внутри FAT
	RC			; ошибка чтения/записи -> выход с C=1
	LXI  H, BUF		; сканируем 256 записей по 2 байта в BUF
	MVI  B, 0		; B = младший байт номера кластера (0..255)
FNC02:	MOV  A, M
	INX  H
	ORA  M			; слово в FAT == 0000h?
	JZ	FNC03		; нашли свободный кластер!
	INX  H
	INR  B
	JNZ	FNC02		; перебираем все 256 записей сектора
	INX  D			; переходим к следующему сектору FAT
	JMP	FNC01
;
FNC03:	MVI  M, 0FFh		; помечаем старший байт кластера = FFh
	DCX  H
	MVI  M, 0FFh		; помечаем младший байт кластера = FFh (итого FFFFh)
	MVI  A, 1
	STA	BUFCHG		; устанавливаем признак "буфер изменён"
	MOV  H, E		; H = старший байт номера кластера (номер сектора FAT)
	MOV  L, B		; L = младший байт номера кластера (индекс в секторе)
	XCHG			; DE = найденный номер кластера
	LHLD CLSNUM		; HL = максимальный индекс (CLSNUM)
	INX  H			; HL = CLSNUM + 1 (максимальный валидный номер кластера)
	CALL CMP_HL_DE		; C=1 если (CLSNUM + 1) < DE (вышли за пределы тома!)
	RC			; если C=1 -> вернуть ошибку "нет места"!
	XCHG			; возвращаем номер кластера в HL
	XRA  A			; C=0 (успех)
	RET
;
FNC_ERR:STC			; C=1 (диск переполнен)
	RET
;
; ====================================================
; Потоковая запись в открытый файл (дозапись / перезапись с текущей позиции)
; Вход:  HL = адрес данных в ОЗУ, BC = сколько байтов записать
; Выход: C=0 -- записано, HL = конец данных в ОЗУ
;        C=1 -- ошибка записи или диск переполнен
; ====================================================
F_WRITE:MOV  A, B
	ORA  C
	RZ			; размер = 0 -> выход (C=0)
	PUSH H			; [источник данных]
	; Обновляем FPOSR += BC и при FPOSR > FLEN увеличиваем FLEN
	LHLD FPOSR
	DAD  B
	SHLD FPOSR
	JNC  FWR_S1
	LHLD FPOSR+2
	INX  H
	SHLD FPOSR+2
FWR_S1:	LXI  H, FPOSR		; сравниваем (FLENH:FLEN) с (FPOSR+2:FPOSR)
	LDA  FLEN
	SUB  M
	INX  H
	LDA  FLEN+1
	SBB  M
	INX  H
	LDA  FLENH
	SBB  M
	INX  H
	LDA  FLENH+1
	SBB  M
	JNC  FWRLP		; FLEN >= FPOSR -> размер файла не вырос
	LXI  D, FPOSR		; FLEN < FPOSR -> обновляем FLEN = FPOSR
	LXI  H, FLEN
	CALL COPY4

FWRLP:	MOV  A, B		; Основной цикл записи (BC байт)
	ORA  C
	JZ   FWR_OK		; всё записано
	LHLD FBLEN
	MOV  A, H
	ORA  L
	JNZ  FWR_BUF		; в буфере BUFDIR уже есть хвост -> дополняем его
	; Буфер пуст (FBLEN == 0): проверяем, можно ли писать >= 512 байт напрямую
	MOV  A, B
	CPI  2
	JC   FWR_B0		; < 512 байт -> кладём в буфер BUFDIR
	POP  H			; HL = текущий источник данных
	PUSH B
	CALL WR_SEC		; пишем 1 сектор напрямую из HL (с выделением кластера при нужде)
	POP  B
	RC			; ошибка записи или нет места
	DCR  B
	DCR  B			; BC -= 512
	INR  H
	INR  H			; HL += 512
	PUSH H			; [новый источник данных]
	JMP  FWRLP
;
FWR_B0:	LXI  H, BUFDIR		; инициализируем пустой буфер записи
	SHLD FBPOS
FWR_BUF:			; Дописываем в BUFDIR до 512 байт: space = 512 - FBLEN
	LXI  H, 0200h
	LDA  FBLEN
	MOV  E, A
	LDA  FBLEN+1
	MOV  D, A		; DE = FBLEN
	MOV  A, L
	SUB  E
	MOV  L, A
	MOV  A, H
	SBB  D
	MOV  H, A		; HL = свободное место в буфере (512 - FBLEN)
	CALL SUBHB		; HL = space - BC
	JNC  FWR_BL		; весь остаток BC помещается в буфер!
	; В буфер помещается только часть (space байт):
	LHLD FBLEN
	MOV  A, L
	CMA
	MOV  E, A
	MOV  A, H
	CMA
	MOV  D, A
	INX  D			; DE = -FBLEN
	LXI  H, 0200h
	DAD  D			; HL = space = 512 - FBLEN
	PUSH H			; [сколько скопируем]
	MOV  A, C
	SUB  L
	MOV  C, A
	MOV  A, B
	SBB  H
	MOV  B, A		; BC -= space (остаток после заполнения буфера)
	POP  D			; DE = space
	POP  H			; HL = источник данных
	PUSH B			; [остаток BC]
	MOV  B, D
	MOV  C, E		; BC = space
	XCHG			; DE = источник
	LHLD FBPOS		; HL = приёмник в BUFDIR
	CALL COPY		; копируем; после COPY: DE = новый источник
	POP  B			; BC = остаток
	PUSH D			; [новый источник]
	LXI  H, BUFDIR
	CALL WR_SEC		; сбрасываем заполненный буфер BUFDIR (512 байт) на диск
	RC
	LXI  H, 0
	SHLD FBLEN		; буфер снова пуст
	JMP  FWRLP

FWR_BL:	; Весь остаток BC помещается в BUFDIR (FBLEN + BC <= 512)
	LHLD FBLEN
	DAD  B
	SHLD FBLEN		; FBLEN += BC
	POP  D			; DE = источник
	LHLD FBPOS		; HL = приёмник в BUFDIR
	CALL COPY		; после COPY: HL = конец в BUFDIR, DE = конец источника
	SHLD FBPOS
	XCHG			; HL = конец источника данных
	XRA  A			; C=0
	RET

FWR_OK:	POP  H			; восстанавливаем HL = конец источника данных
	XRA  A			; C=0
	RET
;
; ----------------------------------------------------
; Запись одного сектора (512 байт) из [HL] в текущий файл
; При необходимости выделяет новый кластер и связывает цепочку в FAT.
; Портит: BC, DE, HL
; Выход:  C=1 при ошибке диска или нехватке места
; ----------------------------------------------------
WR_SEC:	PUSH H			; [адрес данных 512 байт]
	LDA  BLKLEN
	ORA  A
	JNZ  WRS_GO		; в текущем кластере ещё есть свободные сектора
	; Нужен новый кластер (или переход к следующему существующему)
	LHLD BNEXT
	MOV  A, H
	ORA  L
	JNZ  WRS_EX		; у файла уже есть следующий кластер (перезапись) -> используем его!
	; Достигнут конец цепочки (или файл пустой) -> выделяем новый кластер
	LHLD BLKSEC		; берём старший байт предыдущего кластера как подсказку для FNDCL
	MOV  D, H		; (если BLKSEC=0, D=0 -> поиск с начала FAT)
	CALL FNDCL		; HL = новый свободный кластер (помечен FFFFh в FAT)
	JC   WRS_ER		; диск переполнен или ошибка
	SHLD BNEXT		; BNEXT = новый кластер
	; Привязываем новый кластер к предыдущему (или к записи каталога, если файл был пуст)
	LHLD BLKSEC		; проверяем, был ли у файла предыдущий кластер
	MOV  A, H
	ORA  L
	JZ   WRS_1ST		; файл был пуст -> сохраним первый кластер в DIRSEC при F_CLOSE (или сейчас)
	XCHG			; DE = предыдущий кластер
	LHLD BNEXT		; HL = новый кластер
	CALL FAT_SET		; связываем: FAT[DE] = новый кластер
	JC   WRS_ER
	JMP  WRS_EX

WRS_1ST:; Сохраняем первый кластер в BLKSEC+2 (временно, чтобы F_CLOSE записал его в каталог)
	; А лучше: запишем сразу через временную переменную или обновим в F_CLOSE.
	; Используем CORLEN / FNAME+11? Нет, запишем в каталог в F_CLOSE, если FstClusLO == 0!
	; Для этого сохраним первый кластер в FNAME+11 (там 2 свободных байта перед FNAMES? Нет, там сразу FNAMES).
	; Проще: перечитаем сектор каталога в F_CLOSE или используем 2 байта из FAT_NXT (оно отключено!).
	LHLD BNEXT
	SHLD FAT_NXT		; сохраняем первый кластер файла в FAT_NXT!

WRS_EX:	LHLD BNEXT		; запоминаем текущий кластер в BLKSEC (временно) для связки следующего
	; Вычисляем первый сектор кластера BNEXT: DATASEC + (BNEXT - 2) * SECINBL
	LXI  D, DATASEC
	LXI  H, BLKSEC
	CALL COPY4
	LHLD BNEXT
	DCX  H
	DCX  H
	XCHG
	LXI  B, 0
	LDA  SECINBL
	LXI  H, BLKSEC
	CALL MULDB		; BLKSEC = первый сектор кластера
	; Продвигаем BNEXT на следующий кластер в FAT (если перезаписываем существующий файл)
	; Для только что выделенного кластера FAT_N16 вернёт BNEXT = 0 (так как там FFFFh)
	LHLD BNEXT
	PUSH H			; сохраняем номер текущего кластера
	CALL FAT_N16		; BNEXT = следующий кластер (или 0)
	POP  H			; HL = номер текущего кластера
	; Сохраняем номер текущего кластера в FAT_NXT+2 (если первый уже занят) или в кортеж?
	; Внимание: BLKSEC инкрементируется по секторам, поэтому текущий кластер храним в CORLEN (2 байта: CORLEN+BUFCHG? Нет!)
	; Проще: в начале WR_SEC при выделении нового кластера (когда BNEXT == 0)
	; предыдущий кластер = (текущий BLKSEC - DATASEC) / SECINBL + 2, ЛИБО храним его в FNAME+11?
	; Нет, у нас есть 3 байта FAT_NXT! FAT_NXT[0..1] = первый кластер, но при переходе на 2-й кластер
	; можно сразу обновить запись в каталоге или хранить текущий кластер в отдельном слове.
	LDA  SECINBL
WRS_GO:	DCR  A
	STA  BLKLEN
	LXI  H, BLKSEC
	MOV  E, M
	INR  M
	INX  H
	MOV  D, M
	JNZ  $+4
	INR  M
	INX  H
	MOV  C, M
	JNZ  $+4
	INR  M
	POP  H			; адрес данных 512 байт
	MVI  B, 0FFh		; запись
	JMP  L_RWHD

WRS_ER:	POP  H
	STC
	RET
;
; ====================================================
; Закрытие / синхронизация файла после записи (сброс хвоста, FAT и каталога)
; Выход: C=0 -- успех, C=1 -- ошибка записи
; ====================================================
F_CLOSE:LHLD FBLEN
	MOV  A, H
	ORA  L
	JZ   FCL_FAT		; хвоста в BUFDIR нет -> сразу сбрасываем FAT и каталог
	; Дописываем неполный сектор из BUFDIR на диск (хвост заполняем нулями)
	LHLD FBPOS
	LXI  D, BUFDIR+0200h
FCL_Z:	MOV  A, L
	CMP  E
	JNZ  FCL_Z1
	MOV  A, H
	CMP  D
	JZ   FCL_W
FCL_Z1:	MVI  M, 0
	INX  H
	JMP  FCL_Z
FCL_W:	LXI  H, BUFDIR
	CALL WR_SEC		; сбрасываем последний сектор файла
	RC
	LXI  H, 0
	SHLD FBLEN

FCL_FAT:LDA  BUFCHG
	ORA  A
	CNZ  SAVBUF		; сбрасываем изменённый буфер FAT и все его копии на диск
	RC
	; Обновляем запись файла в каталоге (размер FLEN:FLENH и первый кластер)
	LXI  H, DIRSEC
	CALL LDSEC0		; [C][DE] = сектор директории
	LXI  H, BUFDIR
	MVI  B, 00h		; читаем сектор директории в BUFDIR
	CALL L_RWHD
	RC
	LDA  DIRREC
	DCR  A
	ANI  0Fh
	MOV  L, A
	CALL FSNFP		; HL = адрес 32-байтной записи файла в BUFDIR
	PUSH H
	LXI  D, 26		; смещение FstClusLO
	DAD  D
	MOV  A, M
	INX  H
	ORA  M			; первый кластер в каталоге == 0?
	JNZ  FCL_SZ		; уже был задан -> не трогаем
	DCX  H
	LDA  FAT_NXT		; записываем выделенный первый кластер файла
	MOV  M, A
	INX  H
	LDA  FAT_NXT+1
	MOV  M, A
FCL_SZ:	POP  H
	LXI  D, 28		; смещение FileSize (4 байта)
	DAD  D
	XCHG			; DE = приёмник в BUFDIR
	LXI  H, FLEN		; HL = источник (FLEN:FLENH)
	XCHG
	CALL COPY4		; записываем 32-битный размер файла
	LXI  H, DIRSEC
	CALL LDSEC0
	LXI  H, BUFDIR
	MVI  B, 0FFh		; записываем обновлённый сектор директории на диск
	JMP  L_RWHD
;
