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
FSTCLS:	.EQU	SECINBL+1	; первый кластер файла (2 байта)
CURCLS:	.EQU	FSTCLS+2	; текущий кластер файла при записи (2 байта)
BUFSEC:	.EQU	CURCLS+2	; номер сектора, который сейчас считан в буфер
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
FPOSR:	.EQU	FLENH+2		; позиция чтения/записи в файле
FNAME:	.EQU	FPOSR+4		; имя файла (сохраняется при открытии)
FNAMES:	.EQU	FNAME+11	; имя файла в виде строки "8.3" (сохраняется при открытии)
FATTR:	.EQU	FNAMES+13	; атрибуты открытого объекта (или 0FFh = закрыт)
BUFCHG:	.EQU	FATTR+1		; признак "буфер был изменён"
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
;+F_OPEN	; открытие файла, 			DE - имя файла/маска (строка "8.3"), выход: C=1 если файл не найден, +++
;-F_OPNN	; открытие следующего файла
;+F_READ	; потоковое чтение открытого файла,	HL - куда читать, BC - сколько, FPOSR - позиция чтения
;+F_WRITE	; Потоковая запись в открытый файл,	HL - адрес начала данных, BC - размер блока данных для записи в файл
;+F_CLOSE	; Закрытие файла после записи (сброс хвоста, FAT и каталога), Выход: C=0 -- успех, C=1 -- ошибка записи
;+F_CREATE	; Создание нового файла и его открытие,	DE = ASCIIZ-имя файла (строка "8.3"), выход: C=1 -- ошибка
;+F_DEL		; удаление файла,			DE - имя файла/маска (строка "8.3"), выход: C=1 если файл не найден
;+F_REN		; Переименовать открытый файл,		DE = ASCIIZ-строка с новым именем файла ("8.3"), выход: C=1 -- ошибка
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
	LXI  H, 0005Ch		; строка "\", 00h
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
	CALL	$+3
	CALL	$+3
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
	LDA	BUFCHG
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
	STA	BUFCHG		; сбрасываем флаг изменения буфера
	CALL	LDSEC		; [C][DE] = номер сектора в буфере
	CALL	SAVB_W		; пишем основной сектор (в т.ч. в 1-ю копию FAT)
	JC	SAVB_E		; ошибка записи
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
	JNZ	SAVB_OK		; если < FATSEC (заём) или разница >= 65536 -> не FAT1
	LHLD	FATLEN		; сравниваем DE (смещение) с HL (FATLEN)
	CALL	CMP_HL_DE		; C=1 если FATLEN < DE, Z=1 если FATLEN == DE
	JC	SAVB_OK		; DE > FATLEN -> не FAT1
	JZ	SAVB_OK		; DE == FATLEN -> не FAT1
	; Это сектор первой FAT! Дописываем остальные копии (FATNUM - 1)
	LDA	FATNUM
	MOV  B, A		; счётчик копий FAT
	CALL	LDSEC		; восстанавливаем [C][DE] = сектор в FAT1
SAVB_F:	DCR  B
	JZ	SAVB_OK		; все копии записаны
	PUSH B
	LHLD	FATLEN		; прибавляем FATLEN к [C][DE]
	DAD  D
	XCHG
	POP  B
	JNC	$+4
	INR  C			; перенос в старший байт сектора
	CALL	SAVB_W		; пишем сектор в следующую копию FAT
	JNC	SAVB_F
	JMP	SAVB_E		; ошибка записи копии FAT
SAVB_OK:XRA  A			; C=0 (успех)
SAVB_E:	POP  B
	POP  D
	RET

SAVB_W:	PUSH B			; запись сектора [C][DE] из BUF
	PUSH D
	MVI  B, 0FFh
	LXI  H, BUF
	CALL	L_RWHD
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
FAT_N16:LDA	BNEXT+1	; номер следующего кластера файла /256
	CALL	GETFSEC	; [C][DE] = FATSEC + [номер кластера FAT]/256
	CALL	FS_RWBC	; загружаем сектор в BUF (сохранив старый, если BUFCHG=1)
	JC	FAT_EOF	; >> ошибка чтения/записи -- обнуление BNEXT и ret
	LHLD	BNEXT	; номер текущего кластера файла
	MVI H,0
	DAD H		; HL = (HL % 256)*2
	LXI D,BUF
	DAD D		; HL = позиция записи в FAT
	MOV E,M
	INX H
	MOV D,M		; DE = номер следующего кластера
	CALL	CHK_EOF	; номер кластера >= FFF8h? (до FFFFh)
	JZ	   FAT_EOF	; >> обнуление BNEXT и ret
	XCHG
	SHLD	BNEXT	; номер следующего кластера файла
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
	CALL	FS_FF0		; инициализация сканирования текущего каталога
	POP  D
;	JMP	FS_FNDN
FS_FNDN:PUSH D			; <<< искать дальше, в DE ссылка на маску
	CALL	FS_NEXT		; >> получить следующую 32-байтную запись в HL
	POP  D
	RC			; >> конец каталога или ошибка чтения (C=1)
	MOV  A, M		; Проверка на пустую запись (первый байт == 00h означает конец каталога в FAT16)
	ORA  A
	STC
	RZ			; >> достигнут конец каталога (C=1)
	CPI  0E5h		; признак удалённой записи
	JZ	FS_FNDN		; пропускаем удалённую запись
	PUSH H
	LXI  B, 000Bh		; Проверка на LFN-запись длинного имени (атрибут 0Fh) и метку тома (08h)
	DAD  B
	MOV  A, M
	POP  H
	ANI  008h		; бит VOLUME_ID (08h) установлен и у метки тома, и у LFN (0Fh)!
	JNZ	FS_FNDN		; пропускаем LFN и метку тома
	; Проверка имени по маске
	PUSH D
	PUSH H
	CALL	STRMASK		; >> проверка имени файла по маске
	POP  H
	POP  D
	RZ			; >> совпало, возврат (C=0, HL = запись)
	JMP	FS_FNDN		; не совпало, ищем дальше;
;
FS_FF0:	LDA	CWD+1		; второй символ строки текущего пути
	ORA  A
	JNZ	FS_FF1		; -> не корень ФС
	CALL	FAT_EOF		; >> обнуление BNEXT
	LXI  D, ROOTSEC
	LXI  H, BLKSEC
	CALL	COPY4		; копируем начальный сектор корня (из adr(ROOTSEC) в adr(BLKSEC), 4 байта)
	LDA	ROOTLNS
	JMP	FS_FF2
;
FS_FF1:	LHLD	CWDBLK		; номер кластера текущей директории
	SHLD	BNEXT		; номер следующего кластера
	XRA  A
FS_FF2:	STA	BLKLEN		; осталось прочитать секторов в кластере
	XRA  A
	STA	DIRREC
	RET
;
; ----------------------------------------------------
; Переход к следующей 32-байтной записи каталога
; ----------------------------------------------------
FS_NEXT:LDA	DIRREC
	ORA  A
	JNZ	FSNX1		; -> если DIRREC <> 0, сектор уже загружен в BUFDIR
	LHLD	BNEXT		; [NEW] запоминаем текущий кластер подкаталога для FCR_EX
	MOV  A, H
	ORA  L
	JZ	FSNX0
	SHLD	CURCLS
FSNX0:	CALL	FS_RDWR		; вычисление номера следующего сектора каталога
	RC			; если каталог закончился или ошибка FAT -> выход с C=1!
	CALL	SDIRSC		; сохраняем номер сектора текущей директории и читаем сектор в BUFDIR
	RC
	XRA  A
FSNX1:	MOV  L, A
	INR  A
	CPI  10h
	JC	$+4		; если >= 10h, обнулить DIRREC
	XRA  A
	STA	DIRREC		; сохраняем номер следующей записи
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
FAT_EOF:LXI  H, 0		; обнуление BNEXT
	SHLD	BNEXT		; номер следующего кластера файла
	RET
;
COPY4:	LXI  B, 4		; копировать из adr(DE) в adr(HL) 4 байта
COPY:	MOV  A, C
	ORA  A
	JZ	COPY1
	INR  B
COPY1:	LDAX D
	MOV  M, A
	INX  D
	INX  H
	DCR  C
	JNZ	COPY1
	DCR  B
	JNZ	COPY1
	RET
;
; ====================================================
; Сравнение имени записи каталога FAT (11 байт) с маской "8.3"
; Вход:  HL = адрес 11-байтного имени в записи каталога
;        DE = адрес маски поиска (ASCIIZ)
; Выход: Z=1 -- совпало, Z=0 -- не совпало
; ====================================================
STRMASK:PUSH H			; сохраняем адрес записи каталога
	LXI  H, FNAME		; используем FNAME (11 байт) как временный буфер шаблона
	MVI  A, 1		; режим 1 = маска поиска (* и ? разрешены)
	CALL	MK_83
	POP  H			; HL = 11 байт записи каталога
	JC	STRM_NO		; некорректная маска -> не совпало (Z=0)
	LXI  D, FNAME		; DE = 11 байт развёрнутого шаблона
	MVI  C, 11
STRM_LP:LDAX D
	CPI  '?'
	JZ	STRM_NX		; '?' совпадает с любым символом позиции
	CMP  M			; обычное сравнение
	RNZ			; не совпало (Z=0)
STRM_NX:INX  H
	INX  D
	DCR  C
	JNZ	STRM_LP
	RET			; Z=1 -> совпало!
;
STRM_NO:ORA  A			; гарантируем Z=0 (A != 0 после ошибки в MK_83)
	RET
;
; ====================================================
; Разбор строки "8.3" (DE) в 11 байт формата FAT (HL)
; Вход:  DE = ASCIIZ-строка, HL = буфер 11 байт
;        A  = 0 (имя файла) / 1 (маска поиска)
; Выход: C=0 -- успех (DE сохранён); C=1 -- ошибка (A = FFh)
; ====================================================
MK_83:	PUSH D
	MOV  B, A		; B = режим (0 = файл, 1 = маска), храним в B!
	PUSH B			; сохраняем B на время MK8_FL
	MVI  B, 11
	MVI  A, ' '
	CALL	MK8_FL		; заполняем 11 байт пробелами
	POP  B			; восстанавливаем B = режим (0 или 1)
	LDAX D
	ORA  A
	JZ	MK8_ER		; пустая строка -> ошибка
	CPI  '.'
	JNZ	MK8_NM
	; Ведущая точка: разрешена только в режиме маски для "." и ".."
	MOV  A, B		; проверяем режим в B
	ORA  A
	JZ	MK8_ER
	MVI  M, '.'
	INX  H
	INX  D
	LDAX D
	CPI  '.'
	JNZ	MK8_DT		; проверяем конец строки после "."
	MOV  M, A
	INX  D
MK8_DT:	LDAX D
	ORA  A
	JZ	MK8_OK
MK8_ER:	POP  D
	MVI  A, 0FFh
	STC
	RET

MK8_NM:	MVI  C, 8		; 1. Имя (до 8 символов), B = режим
	CALL	MK8_SC
	JC	MK8_ER
	LDAX D
	ORA  A
	JZ	MK8_NT		; точки не было
	CPI  '.'
	JNZ	MK8_ER
	INX  D			; пропускаем '.'
	CALL	MK8_AD		; HL += C (переходим к полю расширения)
	MVI  C, 3		; 2. Расширение (до 3 символов), B = режим
	CALL	MK8_SC
	JC	MK8_ER
	LDAX D
	ORA  A
	JNZ	MK8_ER
MK8_OK:	POP  D
	XRA  A
	RET
;
MK8_NT:	; В маске не было точки: если в буфере последний символ имени (HL+7) == '?',
	; (это бывает при масках "*" или "A*"), заполняем 3 байта расширения символом '?'
	CALL	MK8_AD		; HL += C (теперь HL указывает на поле расширения, HL-1 = последний байт имени)
	DCX  D			; последний считанный символ маски
	LDAX D
	INX  D
	CPI  '*'
	JNZ  MK8_OK		; не было '*' в конце имени -> расширение остаётся пробелами ('   ')
	MVI  A, '?'
	MVI  B, 3
	CALL	MK8_FL		; заполняем 3 байта расширения символом '?'
	JMP  MK8_OK
;
; Заполнение B байт по адресу HL символом A (сохраняет HL)
MK8_FL:	PUSH H
MK8_FL1:MOV  M, A
	INX  H
	DCR  B
	JNZ	MK8_FL1
	POP  H
	RET
;
; HL += C
MK8_AD:	MOV  A, L
	ADD  C
	MOV  L, A
	RNC
	INR  H
	RET
;
; Парсинг секции (до C символов), B = режим (0 = файл, 1 = маска)
MK8_SC:	LDAX D
	ORA  A
	RZ
	CPI  '.'
	RZ
	CPI  ' '
	JZ	MK8_SP		; пробел в маске -> пропускаем хвостовые пробелы
	JC	MK8_SE		; < 20h -> запрещено
	; Проверяем символ A по BADCHR (если режим B=1, сдвигаем таблицу на +2 мимо '*?')
	PUSH H
	PUSH B			; сохраняем B (режим) и C (счётчик символов)
	LXI  H, BADCHR
	DCR  B
	JNZ	MK8_B0		; режим 0 -> проверяем с начала ('*?\/')
	INX  H			; режим 1 -> пропускаем '*?' -> проверяем только '\/'
	INX  H
MK8_B0:	CMP  M
	JZ	MK8_BE		; совпал с запрещённым символом!
	INX  H
	MOV  B, A		; сохраняем проверяемый символ в B
	MOV  A, M
	ORA  A
	MOV  A, B		; восстанавливаем символ в A (флаги не меняются!)
	JNZ	MK8_B0
	POP  B			; восстанавливаем B (режим) и C (счётчик)
	POP  H			; восстанавливаем указатель в буфере
	; Если встретилась '*' (сюда попадём только в режиме маски!) -> заполняем остаток '?'
	CPI  '*'
	JZ	MK8_WL
	; Перевод a..z -> A..Z и запись символа
	CPI  'a'
	JC	MK8_C1
	CPI  'z'+1
	JNC	MK8_C1
	ANI  0DFh
MK8_C1:	MOV  M, A
	INX  H
	INX  D
	DCR  C
	JNZ	MK8_SC
	ORA  A			; C=0
	RET
;
MK8_WL:	PUSH B			; сохраняем B = режим
	MVI  A, '?'		; заполняем оставшиеся C байт секции символом '?'
	MOV  B, C
	CALL	MK8_FL
	POP  B			; восстанавливаем B = режим
MK8_SP:	INX  D			; пропускаем хвост секции до '.', ' ' или 0
	LDAX D
	ORA  A
	RZ
	CPI  '.'
	RZ
	CPI  ' '
	JZ	MK8_SP
	ORA  A
	RET
;
MK8_BE:	POP  B			; очищаем стек при выходе по ошибке!
	POP  H
MK8_SE:	STC
	RET
;
BADCHR:	.DB  02Ah, 03Fh, 05Ch, 02Fh, 0	;'*?\/', 0
;
;; HL - addr for store readed data
;
FS_READ:CALL	FS_RDWR
	RC		; ошибка
	MVI B,00h	; чтение
	JMP	L_RWHD
;
;FS_WRITE:CALL	FS_RDWR
;	RC		; ошибка
;	MVI B,0FFh	; запись
;	JMP	L_RWHD
;--------------------------------------------------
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
FSRD1:	LHLD	BNEXT	; номер следующего кластера файла
	CALL	CALC_BS	; BLKSEC = DATASEC + (HL - 2) * SECINBL
	CALL	FAT_N16	; BNEXT = следующий кластер
	LDA	SECINBL	; число секторов в кластере
FSRD2:	CALL	FSRD3
	POP  H
	RET
;
FSRD3:	DCR  A
	STA	BLKLEN	; осталось прочитать секторов в кластере
	LXI  H, BLKSEC
	MOV  E, M
	INR  M		; номер сектора +1 (в BLKSEC)
	INX  H
	MOV  D, M
	JNZ	$+4
	INR  M
	INX  H
	MOV  C, M	; читаем номер сектора из BLKSEC в (C)(DE)
	RNZ
	INR  M
	RET
;
CALC_BS:PUSH H		; BLKSEC = DATASEC + (HL - 2) * SECINBL
	LXI  D, DATASEC	; первый сектор области данных
	LXI  H,	BLKSEC
	CALL	COPY4	; >> копировать из adr(DE) в adr(HL) 4 байта
	POP  H		; номер следующего кластера файла
	DCX  H
	DCX  H		; DE = BNEXT-2
	XCHG
	LXI  B, 0
	LDA	SECINBL	; число секторов в кластере
	LXI  H,	BLKSEC
MULDB:	CALL	$+3	; adr(HL)[4б]= adr(HL)[4б] + [(BC)(DE)] * A
	CALL	$+3
	CALL	$+3
	RRC
	PUSH PSW
	JNC	MULDB1
	PUSH H
	MOV  A, M	; ADD_D
	ADD  E
	MOV  M, A
	INX  H
	MOV  A, M
	ADC  D
	MOV  M, A
	INX  H
	MOV  A, M
	ADC  C
	MOV  M, A
	INX  H
	MOV  A, M
	ADC  B
	MOV  M, A
	POP  H
MULDB1:	MOV  A, E	; SHL_D
	ADD  A
	MOV  E, A
	MOV  A, D
	ADC  A
	MOV  D, A
	MOV  A, C
	ADC  A
	MOV  C, A
	MOV  A, B
	ADC  A
	MOV  B, A
	POP  PSW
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
	LDA	CWD+1		; мы в корневом каталоге ("\",00)?
	ORA  A
	JNZ	FS_CD4A		; нет -> обычная обработка через FS_FNDF
	LDA	FNAMES		; проверяем первый символ FNAMES
	MVI  D, 02Eh		; "."
	CMP  D
	JNZ	FS_CD4A		; не "." -> ищем в корне
	LDA	FNAMES+1
	ORA  A
	JZ	FS_CD6		; "." в корне -> ничего не делаем, переходим к следующему компоненту!
	CMP  D			; второй символ тоже точка?
	JNZ	FS_CD4A		; ".EXT" -> ищем в корне
	LDA	FNAMES+2
	ORA	A
	JZ	FS_CD6		; ".." в корне -> ничего не делаем, идём дальше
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
	STA	CWD		; восстановить корневой '\' в CWD[0]
	JMP	FS_CD6
;
FS_CD5:	LXI  D, CWD+240		; защита от переполнения буфера CWD
	CALL	CMP_HL_DE
	JNC	FS_CD6		; >> путь глубже 240 символов
	LDA	CWD+1		; [FIX] в корне ("\",00) '\' уже стоит --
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
;	LXI  B, 0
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
	CALL	FS_GETB	; DE = FstClusLO
	XCHG
	SHLD	BNEXT	; младшее слово первого кластера
	SHLD	FSTCLS	; сохраняем исходный первый кластер файла
	XRA  A		; старшее слово = 0 (FAT16)
	STA	BLKLEN	; счётчик секторов в кластере = 0
	POP  B		; BC = адрес записи каталога
	LXI  D, FNAME	; DE = приёмник сырого имени (11 байт)
	LXI  H, FNAMES	; HL = приёмник строки "8.3"
	MVI  A, 8
	CALL	L_NFCP
	MVI  M, '.'
	INX  H
	MVI  A, 3
	CALL	L_NFCP
	MVI  M, 0	; терминатор FNAMES
	LDAX B		; байт атрибута (запись+11)
	STA	FATTR	; сохраняем атрибуты
	ANI  018h
	JNZ	L_FRC0	; каталог или метка тома
	LXI  H, 0011h	; размер: запись+28 = (запись+11)+17
	DAD  B
	XCHG
	LXI  H, FLEN
	CALL	COPY4	; 4 байта little-endian
	RET
;
L_FRCL:	LXI  H, 0	; очистка записи параметров файла
	SHLD	FBLEN
	SHLD	FNAME	; обнуляем начало имени файла
	SHLD	FSTCLS	; обнуляем первый кластер файла
	SHLD	CURCLS
L_FRC0:	PUSH PSW
	LXI  H, FLEN	; обнуляем запись о длине файла и позицию чтения (FLEN, FLENH, FPOSR, FPOSR+2)
	LXI  B, 0008h	; счётчик
L_FRC1:	MOV  M, B
	INX  H
	DCR  C
	JNZ	L_FRC1
	LXI  H, FATTR	; обнуляем атрибуты файла
	MVI  M, 0FFh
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
F_RD0:	CALL	ADV_POS		; Продвигаем позицию чтения: (FPOSR+2:FPOSR) += BC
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
F_RD2:	LXI  H, 0		; FBLEN=0 до чтения, HL сохранён
	SHLD	FBLEN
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
; ----------------------------------------------------
; Продвижение 32-битного указателя FPOSR на BC байт
; Портит: HL, A
; ----------------------------------------------------
ADV_POS:LHLD	FPOSR
	DAD  B
	SHLD	FPOSR
	RNC
	LHLD	FPOSR+2
	INX  H
	SHLD	FPOSR+2
	RET
;
; ====================================================
; Поиск свободного кластера и пометка его FFFFh в FAT
; Внимание: поиск ведётся от сектора CURCLS до конца таблицы, 
;           при большой фрагментированности диска возможны 
;           ложные срабатывания "нет места на диске".
; Вход:  D = старший байт начального кластера (номер сектора внутри FAT)
; Выход: C=0, HL = номер выделенного кластера (2 .. CLSNUM+1)
;        C=1 -- нет свободных кластеров или ошибка чтения/записи
; ====================================================
FNDCL:	MOV  C, E		; C = начальный индекс в первом секторе (0..255)
	MOV  E, D
	MVI  D, 0		; DE = смещение сектора внутри FAT (0 .. FATLEN-1)
FNC01:	LHLD	FATLEN
	CALL	CMP_HL_DE
	JC	FNC_ERR
	JZ	FNC_ERR
	PUSH B			; [C = стартовый индекс]
	PUSH D			; [DE = сектор внутри FAT]
	MOV  A, E
	CALL	GETFSEC
	CALL	FS_RWBC
	POP  D
	POP  B
	RC
	MOV  L, C
	MVI  H, 0
	DAD  H
	LXI  B, BUF
	DAD  B			; HL = BUF + start_index * 2
	MOV  A, L
	RAR
	MOV  B, A		; B = start_index (0..255)
FNC02:	MOV  A, M
	INX  H
	ORA  M
	JZ	FNC03
	INX  H
	INR  B
	JNZ	FNC02
	MVI  C, 0		; следующие сектора сканируем с 0
	INX  D
	JMP	FNC01
;
FNC03:	PUSH H			; сохраняем указатель на старший байт записи в BUF
	MOV  H, E		; H = старший байт номера кластера (сектор FAT)
	MOV  L, B		; L = младший байт номера кластера (индекс в секторе)
	XCHG			; DE = найденный номер кластера
	LHLD	CLSNUM		; HL = максимальный индекс (CLSNUM)
	INX  H			; HL = CLSNUM + 1 (максимальный валидный номер кластера)
	CALL	CMP_HL_DE	; C=1 если (CLSNUM + 1) < DE (вышли за пределы тома!)
	POP  H			; восстанавливаем указатель в BUF
	RC			; если C=1 -> выход ДО модификации буфера!
	MVI  M, 0FFh		; помечаем старший байт кластера = FFh
	DCX  H
	MVI  M, 0FFh		; помечаем младший байт кластера = FFh (итого FFFFh)
	MVI  A, 1
	STA	BUFCHG		; устанавливаем признак "буфер изменён"
	XCHG			; возвращаем номер кластера в HL
	XRA  A			; C=0 (успех)
	RET
;
FNC_ERR:STC			; C=1 (диск переполнен)
	RET
;
; ====================================================
; Потоковая запись в открытый файл
; Вход:  HL = адрес данных в ОЗУ, BC = сколько байтов записать
; Выход: C=0 -- записано, HL = конец данных в ОЗУ
;        C=1 -- ошибка записи или диск переполнен
; ====================================================
F_WRITE:MOV  A, B
	ORA  C
	RZ			; размер = 0 -> выход (C=0)
	LDA	FATTR
	ANI  019h		; 10h (DIRECTORY) | 08h (VOLUME_ID) | 01h (READ_ONLY)
	STC
	RNZ			; запрет записи в каталог, метку тома, Read-Only или закрытый файл -> C=1
	PUSH H			; [источник данных]
	CALL	ADV_POS		; Продвигаем позицию чтения: (FPOSR+2:FPOSR) += BC
FWRLP:	MOV  A, B		; Основной цикл записи (BC байт)
	ORA  C
	JZ	FWR_OK		; всё записано
	LHLD	FBLEN
	MOV  A, H
	ORA  L
	JNZ	FWR_BUF		; в буфере BUFDIR уже есть хвост -> дополняем его
	; Буфер пуст (FBLEN == 0): проверяем прямой путь >= 512 байт
	MOV  A, B
	CPI  2
	JC	FWR_B0		; < 512 байт -> кладём в буфер BUFDIR
	POP  H			; HL = текущий источник данных
	PUSH H
	PUSH B
	CALL	WR_SEC		; пишем 1 сектор напрямую из HL
	POP  B
	POP  H
	RC			; ошибка записи или диск переполнен
	DCR  B
	DCR  B			; BC -= 512
	INR  H
	INR  H			; HL += 512
	PUSH H			; [новый источник данных]
	JMP	FWRLP

FWR_B0:	LXI  H, BUFDIR		; инициализируем пустой буфер записи
	SHLD	FBPOS
FWR_BUF:			; Вычисляем свободное место в буфере: DE = 512 - FBLEN
	LHLD	FBLEN
	XCHG			; DE = FBLEN
	LXI  H, 0200h
	MOV  A, L
	SUB  E
	MOV  L, A
	MOV  A, H
	SBB  D
	MOV  H, A		; HL = space (512 - FBLEN)
	PUSH H			; [space]
	CALL	SUBHB		; HL = space - BC
	POP  D			; DE = space
	JNC	FWR_BL		; весь остаток BC помещается в буфер (space >= BC)
	; В буфер помещается только часть (DE = space байт):
	MOV  A, C
	SUB  E
	MOV  C, A
	MOV  A, B
	SBB  D
	MOV  B, A		; BC -= space (остаток после заполнения буфера)
	POP  H			; HL = источник данных
	PUSH B			; [остаток BC]
	MOV  B, D
	MOV  C, E		; BC = space
	XCHG			; DE = источник
	LHLD	FBPOS		; HL = приёмник в BUFDIR
	CALL	COPY		; копируем; после COPY: DE = новый источник
	POP  B			; BC = остаток
	PUSH D			; [новый источник]
	LXI  H, BUFDIR
	CALL	WR_SEC		; сбрасываем заполненный буфер BUFDIR (512 байт) на диск
	RC
	LXI  H, 0
	SHLD	FBLEN		; буфер снова пуст
	JMP	FWRLP

FWR_BL:	; Весь остаток BC помещается в BUFDIR (FBLEN + BC <= 512)
	LHLD	FBLEN
	DAD  B
	SHLD	FBLEN		; FBLEN += BC
	POP  D			; DE = источник
	LHLD	FBPOS		; HL = приёмник в BUFDIR
	CALL	COPY		; после COPY: HL = конец в BUFDIR, DE = конец источника
	SHLD	FBPOS
	XCHG			; HL = конец источника данных
	XRA  A			; C=0
	RET

FWR_OK:	POP  H			; восстанавливаем HL = конец источника данных
	XRA  A			; C=0
	RET

; ----------------------------------------------------
; Запись одного сектора (512 байт) из [HL] в текущий файл
; При необходимости выделяет новый кластер и связывает цепочку в FAT.
; Выход: C=1 при ошибке диска или нехватке места
; ----------------------------------------------------
WR_SEC:	PUSH H			; [адрес данных 512 байт]
	LDA	BLKLEN
	ORA  A
	JNZ	WRS_GO		; в текущем кластере ещё есть сектора
	LHLD	BNEXT
	MOV  A, H
	ORA  L
	JNZ	WRS_EX		; у файла уже есть следующий кластер -> используем его
	; Достигнут конец цепочки (или файл пуст) -> выделяем новый кластер
	LHLD	CURCLS		; старший байт предыдущего кластера = подсказка для FNDCL
	XCHG			; передаём весь CURCLS (DE) как стартовую точку поиска
	CALL	FNDCL		; HL = новый свободный кластер (помечен FFFFh в FAT)
	JC	WRS_ER		; диск переполнен или ошибка
	PUSH H			; [новый кластер]
	LHLD	CURCLS		; проверяем, был ли у файла предыдущий кластер
	MOV  A, H
	ORA  L
	JNZ	WRS_LNK		; был -> связываем в FAT
	POP  H			; файл был пуст -> сохраняем первый кластер в FSTCLS для F_CLOSE
	SHLD	FSTCLS
	SHLD	CURCLS
	JMP	WRS_NW		; BNEXT уже должен быть 0, FAT_N16 не нужен!
;
WRS_EX:	LHLD	BNEXT
	SHLD	CURCLS		; обновляем текущий кластер файла
	CALL	CALC_BS		; расчёт BLKSEC по CURCLS
	CALL	FAT_N16		; здесь чтение следующего кластера из FAT необходимо
	JMP	WRS_LN
;
WRS_LNK:XCHG			; DE = предыдущий кластер
	POP  H			; HL = новый кластер
	SHLD	CURCLS
	CALL	FAT_SET		; FAT[DE] = новый кластер
	JC	WRS_ER
WRS_NW:	LXI  H, 0		; так как кластер новый, следующего за ним точно нет
	SHLD	BNEXT
;	JMP	WRS_AD		; сразу к расчёту BLKSEC без вызова FAT_N16
WRS_AD:	LHLD	CURCLS		; текущий кластер
	CALL	CALC_BS		; расчёт BLKSEC по CURCLS
WRS_LN:	LDA	SECINBL
WRS_GO:	CALL	FSRD3
	POP  H			; адрес данных 512 байт
	MVI  B, 0FFh		; запись
	JMP	L_RWHD
;
WRS_ER:	POP  H
	STC
	RET
;
; ====================================================
; Закрытие / синхронизация файла после записи
; Сбрасывает хвост сектора, обрезает лишние кластеры по FPOSR,
; обновляет FAT и размер файла в каталоге.
; Выход: C=0 -- успех, C=1 -- ошибка записи
; ====================================================
F_CLOSE:LHLD	FBLEN
	MOV  A, H
	ORA  L
	JZ	FCL_TRN		; хвоста в BUFDIR нет
	; Добиваем остаток BUFDIR до 512 байт нулями (через ZEROMEM)
	LHLD	FBPOS
	XCHG			; DE = FBPOS
	LXI  H, BUFDIR+0200h	; конец буфера BUFDIR
	MOV  A, L
	SUB  E
	MOV  C, A
	MOV  A, H
	SBB  D
	MOV  B, A		; BC = 512 - (FBPOS - BUFDIR) <- сколько занулить байт (1..511)
	XCHG			; HL = FBPOS
	CALL	ZEROMEM		; обнуляем хвост BUFDIR до конца сектора
	LXI  H, BUFDIR
	CALL	WR_SEC		; дописываем последний неполный сектор
	RC
	LXI  H, 0
	SHLD	FBLEN

	; Обрезаем лишние кластеры, если новый размер (FPOSR) меньше старого
FCL_TRN:LXI  D, FPOSR
	LXI  H, FLEN
	CALL	COPY4		; FLEN = FPOSR (новый итоговый размер файла)
	LHLD	CURCLS
	MOV  A, H
	ORA  L
	JZ	FCL_ZR0		; FPOSR == 0 -> освобождаем всю цепочку с первого кластера
	LHLD	BNEXT
	MOV  A, H
	ORA  L
	JZ	FCL_FAT		; хвоста старых кластеров нет -> сразу сбрасываем FAT
	LHLD	CURCLS
	XCHG			; DE = последний актуальный кластер
	LXI  H, 0FFFFh		; помечаем его как конец цепочки
FCL_FR1:CALL	FAT_SET		; записываем HL в FAT[DE], в DE получаем старый следующий кластер
	RC
	JZ	FCL_FAT		; дошли до конца старой цепочки (>= FFF8h)
	LXI  H, 0		; остальные старые кластеры освобождаем (0000h)
	JMP	FCL_FR1
;
FCL_ZR0:LHLD	FSTCLS		; файл обрезан до 0 байт: освобождаем всю старую цепочку
	MOV  A, H
	ORA  L
	JZ	FCL_FAT		; файл и так был пуст
	XCHG			; DE = первый кластер файла
	LXI  H, 0
	JMP	FCL_FR1
;
FCL_FAT:LDA	BUFCHG
	ORA  A
	CNZ	SAVBUF
	RC
	CALL	RDIRSC		; чтение сектора каталога из DIRSEC
	RC
	LDA	DIRREC
	DCR  A
	ANI  0Fh
	MOV  L, A
	CALL	FSNFP		; HL = адрес 32-байтной записи файла в BUFDIR
	PUSH H
	LXI  D, 26		; смещение FstClusLO
	DAD  D
	XCHG			; временно сохраняем указатель на FstClusLO в DE
	LHLD	FLEN		; проверяем 4 байта FLEN..FLENH на ноль
	MOV  A, H
	ORA  L
	LHLD	FLENH
	ORA  H
	ORA  L
	XCHG			; возвращаем указатель на FstClusLO в HL (флаг Z и A=0 сохранены!)
	JNZ	FCL_NZ		; размер > 0
	MOV  M, A		; размер == 0 -> обнуляем FstClusLO
	INX  H
	MOV  M, A
	JMP	FCL_SZ
;
FCL_NZ:	MOV  A, M
	INX  H
	ORA  M			; первый кластер в каталоге == 0?
	JNZ	FCL_SZ		; уже задан -> не трогаем
	DCX  H			; HL = приёмник (FstClusLO в BUFDIR)
	LXI  D, FSTCLS		; DE = источник (первый кластер)
	LXI  B, 2
	CALL	COPY
FCL_SZ:	POP  H
	LXI  D, 28		; смещение FileSize (4 байта)
	DAD  D			; HL = приёмник в BUFDIR
	LXI  D, FLEN		; DE = источник (FLEN:FLENH)
	CALL	COPY4
	MVI  A, 0FFh		; помечаем файл как закрытый
	STA	FATTR
	MOV  B, A
	JMP	LDIRSC		; запись сектора каталога из DIRSEC
;
; ----------------------------------------------------
; Обнуление BC байт начиная с адреса HL
; ----------------------------------------------------
ZEROMEM:MOV  A, B
	ORA  C
	RZ			; если BC == 0 -> ничего делать не нужно
	MVI  M, 0
	INX  H
	DCX  B
	JMP	ZEROMEM
;
; ====================================================
; Создание нового пустого файла в текущем каталоге и его открытие
; Вход:  DE = ASCIIZ-имя файла ("8.3", например "TEST.TXT" или "README")
; Выход: C=0 -- файл создан и открыт (готов к F_WRITE / F_CLOSE)
;        C=1 -- ошибка (файл существует, неверное имя, каталог/диск переполнен)
; ====================================================
F_CREATE:
	LXI  H, FNAME
	XRA  A			; режим 0 = строгое имя файла (* и ? запрещены)
	CALL	MK_83		; проверяем и форматируем DE -> 11 байт в FNAME (DE сохранён)
	RC
	PUSH D
	CALL	FS_FNDF		; проверяем, нет ли уже объекта с таким именем
	POP  D
	CMC
	RC			; уже существует -> C=1
	LXI  H, FNAME
	XRA  A
	CALL	MK_83		; заново записываем чистое имя в FNAME (после STRMASK)
	CALL	FS_FF0		; инициализируем сканирование текущего каталога

	; Ищем свободную (00h) или удалённую (E5h) 32-байтную запись
FCR_LP:	CALL	FS_NEXT		; HL = следующая 32-байтная запись (CURCLS обновляется автоматически)
	JC	FCR_EX		; конец каталога -> попробуем расширить подкаталог (или ошибка диска)
	MOV  A, M
	ORA  A
	JZ	FCR_FD		; 00h -> свободный слот
	CPI  0E5h
	JZ	FCR_FD		; E5h -> удалённый слот
	JMP	FCR_LP
;
	; Расширение подкаталога (если не в корне)
FCR_EX:	LDA  CWD+1
	ORA  A
	STC
	RZ			; корневой каталог расширить нельзя -> C=1
	LHLD	CURCLS
	XCHG
	CALL	FNDCL		; HL = новый свободный кластер
	RC
	PUSH H			; [новый кластер]
	XCHG			; DE = последний кластер каталога
	CALL	FAT_SET		; связываем цепочку каталога в FAT
	JC   FCR_ER
	CALL	SAVBUF
	JC   FCR_ER
	LXI  H, BUFDIR
	LXI  B, 0200h
	CALL	ZEROMEM		; очищаем 512 байт в BUFDIR
	POP  H			; HL = новый кластер каталога
	SHLD	BNEXT
	SHLD	CURCLS
	XRA  A
	STA  BLKLEN
	LDA  SECINBL
	MOV  B, A
FCR_ZL:	PUSH B
	CALL	FS_RDWR		; [C][DE] = очередной сектор нового кластера
	LXI  H, BUFDIR
	MVI  B, 0FFh
	CALL	L_RWHD		; записываем пустой сектор на диск
	POP  B
	RC
	DCR  B
	JNZ  FCR_ZL
	LHLD	CURCLS		; возвращаемся на 0-ю запись 1-го сектора нового кластера
	SHLD	BNEXT
	XRA  A
	STA  BLKLEN
	STA  DIRREC
	JMP  FCR_LP
;
FCR_ER:	POP  H
	STC
	RET
;
	; Свободный слот найден: HL = адрес записи в BUFDIR
FCR_FD:	PUSH H			; [адрес записи]
	LXI  B, 32
	CALL	ZEROMEM		; обнуляем 32 байта записи
	POP  H			; HL = начало записи
	PUSH H
	LXI  D, FNAME
	LXI  B, 11
	CALL	COPY		; копируем 11 байт имени из FNAME в запись
	MVI  M, 20h		; атрибут ARCHIVE (запись+11)
	CALL	WDIRSC		; записываем сектор каталога на диск
	POP  H			; HL = адрес записи в BUFDIR
	RC
	PUSH H
	CALL	L_FRCL		; очищаем параметры открытого файла
	POP  H
	JMP	FS_OPEN		; открываем созданный пустой файл (BNEXT=0, FLEN=0)
;
; ====================================================
; Удаление файла в текущем каталоге (первого найденного по имени/маске)
; Вход:  DE = ASCIIZ-имя или маска файла ("8.3")
; Выход: C=0 -- файл успешно удалён
;        C=1 -- файл не найден, атрибут Read-Only или ошибка диска
; ====================================================
F_DEL:	CALL	FS_FNFF		; ищем первый файл (каталоги и метки уже отсеяны)
	RC			; файл не найден или ошибка чтения -> C=1
	PUSH H			; сохраняем адрес 32-байтной записи в BUFDIR
	LXI  D, 11
	DAD  D
	MOV  A, M		; байт атрибутов (запись+11)
	POP  H
	ANI  01h		; проверка атрибута READ_ONLY (01h)
	STC
	RNZ			; файл только для чтения -> запрет удаления (C=1)
	MVI  M, 0E5h		; помечаем 32-байтную запись как удалённую (E5h)
	CALL	FS_GETB		; DE = FstClusLO (первый кластер удаляемого файла)
	PUSH D			; сохраняем первый кластер на стеке
	CALL	WDIRSC		; Записываем обновлённый сектор каталога (DIRSEC) на диск
	POP  D			; DE = первый кластер файла
	RC			; ошибка записи каталога -> выход с C=1
	MVI  A, 0FFh
	STA	FATTR
	; Освобождаем цепочку кластеров файла в FAT (если файл был не пуст)
	MOV  A, D
	ORA  E
	RZ			; первый кластер == 0 (пустой файл) -> готово (C=0)!
FDL_LP:	LXI  H, 0		; записываем 0000h (свободный кластер) в FAT[DE]
	CALL	FAT_SET		; в DE получаем следующий кластер цепочки
	RC			; ошибка чтения/записи FAT -> выход с C=1
	JNZ	FDL_LP		; если не конец цепочки (>= FFF8h) -> освобождаем следующий
	JMP	SAVBUF		; сбрасываем буфер FAT и все его копии на диск (C=0/1)
;
; ====================================================
; Переименование предварительно открытого файла (после F_OPEN)
; Вход:  DE = ASCIIZ-строка с новым именем файла ("8.3")
; Выход: C=0 -- файл успешно переименован
;        C=1 -- неверное новое имя, файл с таким именем уже существует
;               или ошибка чтения/записи диска
; ====================================================
F_REN:	LXI  H, FNAMES		; используем FNAMES (13 байт) как временный буфер нового имени
	XRA  A			; режим 0 = строгое имя файла (* и ? запрещены)
	CALL	MK_83		; проверяем и форматируем новое имя -> 11 байт в FNAMES
	RC			; недопустимое имя -> C=1
	; Сохраняем координаты открытого файла (DIRSEC и DIRREC), т.к. FS_FNDF их испортит
	LHLD	DIRSEC
	PUSH H
	LDA	DIRSEC+2
	MOV  H, A
	LDA	DIRREC
	MOV  L, A
	PUSH H
	; Проверяем, не занято ли новое имя в текущем каталоге
	CALL	FS_FNDF
	POP  B			; B = старый DIRSEC+2, C = старый DIRREC
	POP  H			; HL = старый DIRSEC (младшие 16 бит)
	CMC			; если файл найден (C=0) -> станет C=1 (имя занято!)
	RC
	; Восстанавливаем координаты переименовываемого файла
	SHLD	DIRSEC
	MOV  A, B
	STA	DIRSEC+2
	MOV  A, C
	STA	DIRREC
	CALL	RDIRSC		; Перечитываем сектор каталога в BUFDIR
	RC
	; Находим 32-байтную запись по DIRREC и записываем новые 11 байт имени
	LDA	DIRREC
	DCR  A
	ANI  0Fh
	MOV  L, A
	CALL	FSNFP		; HL = адрес 32-байтной записи в BUFDIR
	LXI  D, FNAMES		; DE = 11 байт нового имени
	LXI  B, 11
	CALL	COPY		; копируем новое имя поверх старого
;	JMP	WDIRSC		; Записываем обновлённый сектор каталога обратно на диск
;
;-------------------------------------
WDIRSC:	MVI  B, 0FFh	; запись сектора каталога
	JMP	LDIRSC
RDIRSC:	MVI  B, 00h	; чтение сектора каталога
LDIRSC:	LXI  H, DIRSEC
	CALL	LDSEC0
	LXI  H, BUFDIR
	JMP	L_RWHD
;
SDIRSC:	LXI  H, DIRSEC		; сохраняем номер сектора текущей директории
	MOV  M, E
	INX  H
	MOV  M, D
	INX  H
	MOV  M, C
	LXI  H, BUFDIR
	MVI  B, 00h		; чтение
	JMP	L_RWHD		; >>> IDE читать сектор в BUFDIR
;
