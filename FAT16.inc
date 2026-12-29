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
FBLEN:	.EQU	BNEXT+2		; сколько непрочитанных байт сейчас осталось в буфере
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
FTIME:	.EQU	CLSNUM+2	; текущее время в формате FAT16 (2 байта: ЧЧЧЧЧМММ МММССССС)
FDATE:	.EQU	FTIME+2		; текущая дата в формате FAT16 (2 байта: ГГГГГГГМ МММДДДДД)
EBUF16:	.EQU	FDATE+2		; конец буферов и данных FAT16
;
;+FS_RST	; перечитать ФС
;+FS_FNFF	; поиск первого файла, 			DE - имя файла/маска (строка "8.3"), выход: HL - ссылка на строку записи FAT
;+FS_FNFN	; поиск следующего файла, 		DE - имя файла/маска (строка "8.3"), выход: HL - ссылка на строку записи FAT
;+FS_FNDF	; поиск первого файла/директории, 	DE - имя файла/маска (строка "8.3"), выход: HL - ссылка на строку записи FAT
;+FS_FNDN	; поиск следующего файла/директории, 	DE - имя файла/маска (строка "8.3"), выход: HL - ссылка на строку записи FAT
;+FS_CHDIR	; смена текущей директории,		DE - ссылка на имя директории
;+FS_MD		; создание новой директории,		DE - ссылка на имя директории
;+FS_RD		; удаление пустой директории,		DE - ссылка на имя директории
;+F_OPEN	; открытие файла, 			DE - имя файла/маска (строка "8.3"), выход: C=1 если файл не найден, +++
;-F_OPNN	; открытие следующего файла
;+F_READ	; потоковое чтение открытого файла,	HL - куда читать, BC - сколько, FPOSR - позиция чтения
;+F_SEEK	; Перемещение позиции чтения в файле,	(E)(HL) = новая 24-битная позиция от начала файла, выход: C=1 -- ошибка (файл закрыт/изменён, позиция > FLEN или ошибка FAT)
;+F_WRITE	; Потоковая запись в открытый файл,	HL - адрес начала данных, BC - размер блока данных для записи в файл
;+F_CLOSE	; Закрытие файла после записи (сброс хвоста, FAT и каталога), Выход: C=0 -- успех, C=1 -- ошибка записи
;+F_CREATE	; Создание нового файла и его открытие,	DE = ASCIIZ-имя файла (строка "8.3"), выход: C=1 -- ошибка
;+F_DEL		; удаление открытого файла,		выход: C=1 -- файл закрыт, каталог, метка тома, Read-Only или ошибка диска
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
	STA	BUFCHG		; сбрасываем флаг изменения буфера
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
	JMP	CHK_EOF		; проверка на маркер конца FFF8h..FFFFh
;	RET
;
CHK_EOF:			; проверка на маркер конца FFF8h..FFFFh
	MOV  A, D
	ORA  E
	RZ			; DE == 0 -> Z=1 (конец цепочки / пустой кластер!)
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
	RC			; если каталог закончился или ошибка FAT -> выход с C=1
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
GETREC:	LDA	DIRREC
	DCR  A
	ANI  0Fh
	MOV  L, A
	JMP	FSNFP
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
	CALL	FRN_NM	; копирование ИФ из адреса в BC в FNAME (11 байт) в FNAMES (8.3)
	LDAX B		; байт атрибута (запись+11)
	STA	FATTR	; сохраняем атрибуты
	ANI  018h
	JNZ	L_FRC0	; каталог или метка тома
	LXI  H, 0011h	; размер: запись+28 = (запись+11)+17
	DAD  B
	XCHG
	LXI  H, FLEN
	JMP	COPY4	; 4 байта little-endian
;	RET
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
; FBLEN = размер валидных данных в BUFDIR (0..512), смещение = FPOSR & 01FFh
; Вход:  HL = адрес приёмника, BC = сколько байтов прочитать
; Выход: C=0 -- прочитано, HL = конец приёмника
;        C=1 -- ошибка чтения (FBLEN обнулён, FPOSR = фактически прочитано)
; ====================================================
F_READ:	LDA	FATTR
	ANI	018h		; запрет для закрытого файла (FFh), каталога (10h) и метки (08h)
	STC
	RNZ
	MOV  A, B
	ORA  C
	RZ			; BC == 0 -> выход (C=0, HL без изменений)
	PUSH H			; [приёмник]
	; Вычисляем остаток файла: (FLENH:FLEN) - (FPOSR+2:FPOSR)
	LXI  H, FPOSR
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
	POP  H			; HL = младшее слово остатка
	JC	F_RDEF		; FPOSR > FLEN -> EOF
	ORA  E
	JNZ	F_RDLP		; остаток >= 65536 байт -> BC точно помещается
	PUSH H
	CALL	SUBHB		; HL = [остаток] - [BC]
	POP  H
	JNC	F_RDLP		; остаток >= BC -> читаем весь BC
	MOV  B, H		; остаток < BC -> обрезаем BC до остатка
	MOV  C, L
;
F_RDLP:	MOV  A, B		; Основной цикл чтения (BC байт)
	ORA  C
	JZ	F_RDEF		; всё прочитано -> выход
	; Вычисляем смещение в BUFDIR: DE = FPOSR & 01FFh
	LHLD	FPOSR
	MOV  A, H
	ANI  001h
	MOV  D, A
	MOV  E, L		; DE = offset (0..511)
	; Проверяем остаток в буфере: HL = FBLEN - offset
	LHLD	FBLEN
	MOV  A, L
	SUB  E
	MOV  L, A
	MOV  A, H
	SBB  D
	MOV  H, A		; HL = avail (сколько непрочитанных байт осталось в BUFDIR)
	JC	F_RD1		; FBLEN < offset (буфер пуст или неактуален)
	ORA  L
	JZ	F_RD1		; avail == 0 -> буфер исчерпан
	; В буфере есть HL > 0 байт: вычисляем chunk = min(BC, HL)
	PUSH D			; [offset]
	PUSH H			; [avail]
	CALL	SUBHB		; HL = avail - BC
	POP  D			; DE = avail
	JNC	F_RD3		; avail >= BC -> забираем весь остаток BC
	; avail < BC -> забираем весь остаток буфера (DE байт)
	MOV  A, C
	SUB  E
	MOV  C, A
	MOV  A, B
	SBB  D
	MOV  B, A		; BC -= avail
	POP  H			; HL = offset
	PUSH B			; [остаток BC]
	MOV  B, D
	MOV  C, E		; BC = avail (сколько копировать)
	LXI  D, BUFDIR
	DAD  D			; HL = BUFDIR + offset
	XCHG			; DE = источник (BUFDIR + offset)
	POP  H			; HL = остаток BC (временно)
	XTHL			; стек: [остаток BC], HL = приёмник
	PUSH B			; [avail]
	LDA	FATTR		; если бит 6 == 1 (режим F_SEEK) -> не копируем в ОЗУ!
	ANI	040h
	CZ	COPY		; копируем; после COPY: HL = новый приёмник
	POP  B			; BC = avail
	CALL	ADV_POS		; FPOSR += avail
;;	XCHG
	LXI  H, 0
	SHLD	FBLEN		; FBLEN = 0 (буфер исчерпан)
	POP  B			; BC = остаток запроса
	PUSH H			; [новый приёмник]
;
F_RD1:	MOV  A, B		; Буфер пуст: выбираем прямой путь (>= 512) или через BUFDIR
	CPI  2
	JNC	F_RD2
	LXI  H, BUFDIR
	PUSH B
	CALL	FS_READ		; читаем 1 сектор (512 байт) в BUFDIR
	POP  B
	JC	F_RDER
	LXI  H, 0200h
	SHLD	FBLEN		; FBLEN = 512
	JMP	F_RDLP
;
F_RD2S:	CALL	FS_RDWR		; [NEW] только обновляем BLKSEC / BNEXT без чтения диска!
	JMP	F_RD2E
;
F_RD2:	LXI  H, 0		; FBLEN=0 до чтения, HL сохранён
	SHLD	FBLEN
	POP  H			; HL = приёмник
	PUSH H
	PUSH B
	LDA	FATTR		; [NEW] проверяем режим F_SEEK
	ANI	040h
	JNZ	F_RD2S		; в режиме F_SEEK пропускаем чтение сектора с диска!
	CALL	FS_READ		; читаем 1 сектор напрямую в [HL]
F_RD2E:	POP  B
	JC	F_RDER
	POP  H
	DCR  B
	DCR  B			; BC -= 512
	INR  H
	INR  H			; HL += 512
	PUSH H			; [новый приёмник]
	PUSH B
	LXI  B, 0200h
	CALL	ADV_POS		; FPOSR += 512
	POP  B
	JMP	F_RDLP
;
F_RD3:	; Весь остаток BC есть в буфере (avail >= BC)
	POP  H			; HL = offset
	LXI  D, BUFDIR
	DAD  D			; HL = BUFDIR + offset
	XCHG			; DE = источник
	POP  H			; HL = приёмник
	PUSH B			; [BC]
	LDA	FATTR		; [NEW] проверяем режим F_SEEK
	ANI	040h
	CZ	COPY		; HL = конец приёмника
	POP  B			; BC = прочитано
	PUSH H			; [конец приёмника]
	CALL	ADV_POS		; FPOSR += BC
F_RDEF:	POP  H			; HL = конец приёмника
	XRA  A			; C=0
	RET
;
F_RDER:	LXI  H, 0
	SHLD	FBLEN		; сбрасываем буфер при ошибке
	POP  H			; очищаем стек от [приёмник]
	STC			; C=1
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
; Поиск свободного кластера (циклически от DE) и пометка его FFFFh в FAT
; Вход:  DE = начальный кластер (0 -> поиск с начала, от 2)
; Выход: C=0, HL = номер выделенного кластера (2 .. CLSNUM+1)
;        C=1 -- нет свободных кластеров или ошибка диска
; ====================================================
FNDCL:	MOV  A, D
	ORA  E
	MOV  C, E		; C = начальный индекс в секторе
	MOV  E, D		; E = начальный сектор FAT (0..255)
	MVI  D, 0		; D = 0 (разрешён переход на 2-й проход)
	JNZ	FNC01
	MVI  C, 2		; если DE == 0: начинаем с кластера 2...
	DCR  D			; ...и сразу ставим D = FFh (2-й проход не нужен)
FNC01:	PUSH B			; [C = стартовый индекс]
	PUSH D			; [D = флаг прохода, E = сектор FAT]
	MOV  A, E
	CALL	GETFSEC
	CALL	FS_RWBC
	POP  D
	POP  B
	RC			; ошибка чтения/записи диска -> C=1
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
	JZ	FNC03		; нашли свободную запись (0000h)
	INX  H
	INR  B
	JNZ	FNC02
	MVI  C, 0		; следующие сектора сканируем с индекса 0
	INR  E
	JNZ	FNC01
FNC_WRP:INR  D			; D: 00h -> 01h (1-й проход окончен), FFh -> 00h (2-й окончен)
	JZ	FNC_ERR		; если было FFh -> оба прохода завершены, диск полон!
	MVI  D, 0FFh		; помечаем, что идёт финальный проход
	MVI  E, 0		; с 0-го сектора FAT
	MVI  C, 2		; с кластера 2 (0 и 1 зарезервированы)
	JMP	FNC01
;
FNC03:	PUSH D			; [D = флаг прохода, E = сектор FAT]
	PUSH H			; [указатель на старший байт в BUF]
	MOV  H, E		; H = старший байт кластера
	MOV  L, B		; L = младший байт кластера
	XCHG			; DE = найденный номер кластера
	LHLD	CLSNUM
	INX  H			; HL = CLSNUM + 1 (максимальный валидный кластер)
	CALL	CMP_HL_DE	; C=1 если (CLSNUM + 1) < DE
	POP  H
	POP  B			; B = флаг прохода, C = сектор FAT
	MOV  D, B		; восстанавливаем флаг прохода в D
	JC	FNC_WRP		; вышли за границу тома -> переход на начало FAT!
	MVI  M, 0FFh		; помечаем кластер как FFFFh
	DCX  H
	MVI  M, 0FFh
	MVI  A, 1
	STA	BUFCHG
	XCHG			; HL = номер выделенного кластера
	XRA  A			; C=0 (успех)
	RET
;
FNC_ERR:STC
	RET
;
; ====================================================
; Потоковая запись в открытый файл (приёмник = BUFDIR + FBLEN)
; Вход:  HL = адрес данных в ОЗУ, BC = сколько байтов записать
; Выход: C=0 -- записано, HL = конец данных в ОЗУ
;        C=1 -- ошибка записи или диск переполнен (FPOSR = фактически записано)
; ====================================================
F_WRITE:MOV  A, B
	ORA  C
	RZ			; размер = 0 -> выход (C=0)
	LDA	FATTR
	MOV  D, A
	ANI  019h		; 10h (DIRECTORY) | 08h (VOLUME_ID) | 01h (READ_ONLY)
	STC
	RNZ			; запрет записи в каталог, метку тома, Read-Only или закрытый файл -> C=1
	MVI  A, 080h		; помечаем файл как изменённый (устанавливаем бит 7)
	ORA  D
	STA	FATTR
	PUSH H			; [источник данных]
;
FWRLP:	MOV  A, B		; Основной цикл записи (BC байт)
	ORA  C
	JZ	FWR_OK		; всё записано
	LHLD	FBLEN
	MOV  A, H
	ORA  L
	JNZ	FWR_BUF		; в BUFDIR есть неполный хвост -> дополняем его
	MOV  A, B		; Буфер пуст (FBLEN == 0): проверяем прямой путь >= 512 байт
	CPI  2
	JC	FWR_BUF		; < 512 байт -> кладём в BUFDIR (FBLEN уже 0!)
	POP  H			; HL = текущий источник данных
	PUSH H
	PUSH B
	CALL	WR_SEC		; пишем 1 сектор напрямую из HL
	POP  B
	POP  H
	JC	F_WRER		; ошибка записи или диск переполнен
	DCR  B
	DCR  B			; BC -= 512
	INR  H
	INR  H			; HL += 512
	PUSH H			; [новый источник данных]
	PUSH B
	LXI  B, 0200h
	CALL	ADV_POS		; FPOSR += 512
	POP  B
	JMP	FWRLP
;
FWR_BUF:LHLD	FBLEN		; Вычисляем свободное место в буфере: DE = 512 - FBLEN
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
	PUSH D			; [space]
	LHLD	FBLEN
	LXI  B, BUFDIR
	DAD  B			; HL = BUFDIR + FBLEN (приёмник)
	POP  B			; BC = space (сколько копировать)
	XCHG			; DE = источник
	PUSH B			; [space]
	MOV  A, B
	ORA  C
	CNZ	COPY		; копируем; после COPY: DE = новый источник
	POP  B			; BC = space
	CALL	ADV_POS		; FPOSR += space
	POP  B			; BC = остаток
	PUSH D			; [новый источник]
	LXI  H, BUFDIR
	CALL	WR_SEC		; сбрасываем заполненный буфер BUFDIR (512 байт) на диск
	JC	F_WRER		; при ошибке FPOSR и BC уже содержат точные значения!
	LXI  H, 0
	SHLD	FBLEN		; буфер снова пуст
	JMP	FWRLP
;
FWR_BL:	; Весь остаток BC помещается в BUFDIR (FBLEN + BC <= 512)
	LHLD	FBLEN
	PUSH H			; [старый FBLEN]
	DAD  B
	SHLD	FBLEN		; FBLEN += BC
	POP  H			; HL = старый FBLEN
	LXI  D, BUFDIR
	DAD  D			; HL = BUFDIR + старый FBLEN (приёмник)
	POP  D			; DE = источник
	PUSH B			; [BC]
	CALL	COPY		; после COPY: DE = конец источника данных
	POP  B			; BC = записано
	PUSH D			; [конец источника данных]
	CALL	ADV_POS		; FPOSR += BC
FWR_OK:	POP  H			; HL = конец источника данных
	XRA  A			; C=0
	RET
;
F_WRER:	POP  H			; снимаем со стека указатель источника
	STC			; C=1 (ошибка)
	RET
;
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
F_CLOSE:LDA	FATTR
	CPI  0FFh
	JZ	FCL_SKP		; файл уже закрыт -> ничего не делаем (C=0)
	ANI  080h		; файл изменялся через F_WRITE?
	JZ	FCL_RO		; нет (открывался только для чтения) -> просто закрываем!
	LHLD	FBLEN
	MOV  A, H
	ORA  L
	JZ	FCL_TRN		; хвоста в BUFDIR нет
	; Добиваем остаток BUFDIR до 512 байт нулями (через ZEROMEM)
	XCHG			; DE = FBLEN
	LXI  H, 0200h
	MOV  A, L
	SUB  E
	MOV  C, A
	MOV  A, H
	SBB  D
	MOV  B, A		; BC = 512 - FBLEN (сколько байт занулить)
	LXI  H, BUFDIR
	DAD  D			; HL = BUFDIR + FBLEN
	CALL	ZEROMEM		; обнуляем хвост BUFDIR до конца сектора
	LXI  H, BUFDIR
	CALL	WR_SEC		; дописываем последний неполный сектор
	RC
	LXI  H, 0
	SHLD	FBLEN
FCL_TRN:LXI  D, FPOSR		; Обрезаем лишние кластеры, если новый размер (FPOSR) меньше старого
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
	CALL	GETREC		; HL = адрес 32-байтной записи файла в BUFDIR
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
	CALL	SET_TM		; обновляем WrtTime и WrtDate (+22..+25), если FDATE != 0
	LXI  D, 28		; смещение FileSize (4 байта)
	DAD  D			; HL = приёмник в BUFDIR
	LXI  D, FLEN		; DE = источник (FLEN:FLENH)
	CALL	COPY4
	MVI  A, 0FFh		; помечаем файл как закрытый
	STA	FATTR
	MOV  B, A
	JMP	LDIRSC		; запись сектора каталога из DIRSEC
;
FCL_RO:	MVI  A, 0FFh		; закрытие файла без записи на диск
	STA	FATTR
FCL_SKP:XRA  A			; C=0 (успех)
	RET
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
; Вход:  DE = ASCIIZ-имя файла ("8.3")
; Выход: C=0 -- файл создан и открыт; C=1 -- ошибка
; ====================================================
F_CREATE:
	MVI  A, 20h		; атрибут ARCHIVE
	CALL	FCR_OBJ		; создаём запись в каталоге (HL = запись в BUFDIR)
	RC
	PUSH H
	CALL	WDIRSC		; записываем сектор каталога на диск
	POP  H
	RC
	PUSH H
	CALL	L_FRCL		; очищаем параметры открытого файла
	POP  H
	JMP	FS_OPEN		; открываем созданный пустой файл (BNEXT=0, FLEN=0)
;
; ====================================================
; Создание новой директории в текущем каталоге
; Вход:  DE = ASCIIZ-имя директории ("8.3")
; Выход: C=0 -- директория создана; C=1 -- ошибка
; ====================================================
FS_MD:	MVI  A, 10h		; атрибут DIRECTORY
	CALL	FCR_OBJ		; создаём запись в каталоге (HL = запись в BUFDIR)
	RC
	PUSH H			; [адрес записи в BUFDIR]
	LHLD	CWDBLK
	XCHG
	CALL	FNDCL		; HL = новый кластер директории (помечен FFFFh в FAT)
	POP  D			; DE = адрес записи в BUFDIR
	RC			; диск переполнен -> C=1
	PUSH H			; [новый кластер директории]
	XCHG			; HL = адрес записи в BUFDIR
	LXI  D, 26		; смещение FstClusLO
	DAD  D
	POP  B			; BC = новый кластер директории
	PUSH B			; [новый кластер директории]
	MOV  M, C		; FstClusLO (младший байт)
	INX  H
	MOV  M, B		; FstClusLO (старший байт)
	CALL	WDIRSC		; записываем обновлённый сектор родительского каталога
	POP  H			; HL = новый кластер директории
	RC
	CALL	FMD_ZC		; сбрасываем FAT и обнуляем все сектора нового кластера
	RC
	; Заполняем записи "." (в BUFDIR) и ".." (в BUFDIR+32)
	LXI  H, BUFDIR
	CALL	FMD_DT		; запись "."
	MVI  M, '.'		; первая точка (FMD_DT оставляет HL на BUFDIR+0)
	LXI  D, 26
	DAD  D
	LDA	CURCLS
	MOV  M, A
	INX  H
	LDA	CURCLS+1
	MOV  M, A
	; Запись ".."
	LXI  H, BUFDIR+32
	CALL	FMD_DT		; запись ".."
	MVI  M, '.'
	INX  H
	MVI  M, '.'
	LXI  D, 25		; (BUFDIR+33) + 25 = BUFDIR+58 (FstClusLO для "..")
	DAD  D
	LDA	CWDBLK
	MOV  M, A
	INX  H
	LDA	CWDBLK+1
	MOV  M, A
	; Записываем 1-й сектор нового кластера на диск
	LHLD	CURCLS
	SHLD	BNEXT		; BNEXT=0 после FMD_ZC -- восстанавливаем, тогда FS_RDWR сам посчитает BLKSEC от BNEXT
	CALL	FS_RDWR		; [C][DE] = 1-й сектор нового кластера
	LXI  H, BUFDIR
	MVI  B, 0FFh
	JMP	L_RWHD
;
; --- Подготовка 11 пробелов и атрибута 10h в записи [HL] (сохраняет HL) ---
FMD_DT:	PUSH H
	MVI  B, 11
	MVI  A, ' '
	CALL	MK8_FL
	LXI  D, 11
	DAD  D
	MVI  M, 10h		; атрибут DIRECTORY
	POP  H
	RET
;
; --- Сброс FAT и обнуление всех секторов кластера HL ---
FMD_ZC:	SHLD	BNEXT
	SHLD	CURCLS
	CALL	SAVBUF		; сбрасываем изменённую таблицу FAT на диск
	RC
	LXI  H, BUFDIR
	LXI  B, 0200h
	CALL	ZEROMEM		; очищаем 512 байт в BUFDIR
	XRA  A
	STA	BLKLEN
	LDA	SECINBL
	MOV  B, A
FMD_ZL:	PUSH B
	CALL	FS_RDWR		; [C][DE] = очередной сектор кластера
	LXI  H, BUFDIR
	MVI  B, 0FFh
	CALL	L_RWHD		; записываем пустой сектор на диск
	POP  B
	RC
	DCR  B
	JNZ	FMD_ZL
	RET
;
; ====================================================
; Общая ПП: поиск/выделение слота и создание 32-байтной записи в каталоге
; Вход:  DE = ASCIIZ-имя ("8.3"), A = атрибут (20h или 10h)
; Выход: C=0, HL = адрес 32-байтной записи в BUFDIR; C=1 -- ошибка
; ====================================================
FCR_OBJ:PUSH PSW		; [атрибут]
	LXI  H, FNAME
	XRA  A			; режим 0 = строгое имя файла (* и ? запрещены)
	CALL	MK_83		; проверяем и форматируем DE -> 11 байт в FNAME
	JC	FCR_E0
	CALL	FS_FNDF		; проверяем, нет ли уже объекта с таким именем
	CMC
	JC	FCR_E0		; уже существует -> C=1
	CALL	FS_FF0		; инициализируем сканирование текущего каталога
FCR_LP:	CALL	FS_NEXT		; HL = следующая 32-байтная запись (CURCLS обновляется)
	JC	FCR_EX		; конец каталога -> попробуем расширить подкаталог
	MOV  A, M
	ORA  A
	JZ	FCR_FD		; 00h -> свободный слот
	CPI  0E5h
	JZ	FCR_FD		; E5h -> удалённый слот
	JMP	FCR_LP
;
FCR_EX:	LDA	CWD+1
	ORA  A
	STC
	JZ	FCR_E0		; корневой каталог расширить нельзя -> C=1
	LHLD	CURCLS
	XCHG
	PUSH D
	CALL	FNDCL		; HL = новый свободный кластер
	POP  D
	JC	FCR_E0
	PUSH H			; [новый кластер]
	CALL	FAT_SET		; связываем цепочку каталога в FAT
	POP  H			; восстанавливаем новый кластер в HL
	JC	FCR_E0
	CALL	FMD_ZC		; сбрасываем FAT и обнуляем сектора нового кластера
	JC	FCR_E0
	LHLD	CURCLS		; CURCLS = новый кластер (FMD_ZC его сохранил),
	SHLD	BNEXT		; а BNEXT снесён FAT_EOF внутри FMD_ZC
	XRA  A
	STA	BLKLEN
	STA	DIRREC
	JMP	FCR_LP
;
FCR_FD:	PUSH H			; [адрес записи]
	LXI  B, 32
	CALL	ZEROMEM		; обнуляем 32 байта записи
	POP  H			; HL = начало записи
	PUSH H
	LXI  D, FNAME
	LXI  B, 11
	CALL	COPY		; копируем 11 байт имени из FNAME в запись
	POP  H			; HL = начало записи
	POP  PSW		; A = атрибут
	PUSH H
	LXI  D, 11
	DAD  D
	MOV  M, A		; записываем байт атрибута (запись+11)
	POP  H			; возвращаем HL = начало 32-байтной записи в BUFDIR
	CALL	SET_TM		; записываем FTIME:FDATE в WrtTime/WrtDate (+22..+25)
	XRA  A			; C=0 (успех)
	RET
;
FCR_E0:	POP  PSW		; снимаем [атрибут] со стека
	STC
	RET
;
; ====================================================
; Удаление открытого файла (после F_OPEN, F_CREATE или F_WRITE)
; Выход: C=0 -- файл успешно удалён (хэндл закрыт, FATTR = FFh)
;        C=1 -- файл закрыт, каталог, метка тома, Read-Only или ошибка диска
; ====================================================
F_DEL:	LDA	FATTR
	ANI	019h		; запрет только для: закрытого (FFh), каталога (10h), метки (08h), Read-Only (01h)
	STC
	RNZ
	LHLD	FSTCLS		; берём первый кластер файла из FSTCLS
	XCHG			; DE = первый кластер файла -> общий хвост FDL_OB
;
; --- Общий хвост удаления объекта из каталога и освобождения цепочки DE ---
; Вход: DIRSEC, DIRREC = координаты записи, DE = первый кластер объекта (0 = пустой)
FDL_OB:	PUSH D			; [первый кластер объекта]
	CALL	RDIRSC		; перечитываем сектор каталога в BUFDIR
	JC	FDL_ER
	CALL	GETREC		; HL = адрес 32-байтной записи в BUFDIR
	MVI  M, 0E5h		; помечаем запись удалённой (E5h)
	CALL	WDIRSC		; записываем обновлённый сектор каталога на диск
	JC	FDL_ER
	LXI  H, 0
	SHLD	FBLEN		; сбрасываем буфер недописанных данных
	MVI  A, 0FFh
	STA	FATTR		; закрываем хэндл
	POP  D			; DE = первый кластер объекта
	MOV  A, D
	ORA  E
	RZ			; первый кластер == 0 -> готово (C=0)
FDL_LP:	LXI  H, 0		; записываем 0000h (свободный кластер) в FAT[DE]
	CALL	FAT_SET		; в DE получаем следующий кластер цепочки
	RC			; ошибка чтения/записи FAT -> C=1
	JNZ	FDL_LP		; не конец цепочки -> освобождаем следующий
	JMP	SAVBUF		; сбрасываем буфер FAT и все его копии на диск (C=0/1)
;
FDL_ER:	POP  D
	RET
;
; ====================================================
; Удаление пустой директории в текущем каталоге
; Вход:  DE = ASCIIZ-имя директории ("8.3")
; Выход: C=0 -- директория удалена
;        C=1 -- не найдена, не директория, не пуста, Read-Only или ошибка диска
; ====================================================
FS_RD:	LXI  H, FNAME
	XRA  A			; режим 0 = строгое имя (*, ? и ведущая точка запрещены!)
	CALL	MK_83
	RC
	CALL	FS_FNDF		; ищем объект в текущем каталоге
	RC			; не найдено -> C=1
	PUSH H
	LXI  B, 11
	DAD  B
	MOV  A, M		; байт атрибута (запись+11)
	POP  H
	ANI  019h		; проверяем биты: DIRECTORY(10h), VOLUME_ID(08h), READ_ONLY(01h)
	CPI  010h		; должен быть установлен ТОЛЬКО DIRECTORY (10h), без VOLUME_ID и READ_ONLY!
	STC
	RNZ			; не директория или Read-Only -> C=1
	CALL	FS_GETB		; DE = FstClusLO удаляемой директории
	LHLD	CWDBLK
	CALL	CMP_HL_DE	; защита: DE == CWDBLK (корень или текущий каталог)?
	STC
	RZ			; нельзя удалить текущий каталог / корень -> C=1
	; Сохраняем координаты записи в родителе (DIRSEC, DIRREC) и первый кластер (DE)
	LHLD	DIRSEC
	PUSH H
	LDA	DIRSEC+2
	MOV  H, A
	LDA	DIRREC
	MOV  L, A
	PUSH H
	PUSH D			; [FstClusLO удаляемой директории]
	; Настраиваем FS_NEXT на сканирование содержимого удаляемой директории
	XCHG
	SHLD	BNEXT
	XRA  A
	STA	BLKLEN
	STA	DIRREC
FRD_CK:	CALL	FS_NEXT		; читаем очередную 32-байтную запись подкаталога
	JC	FRD_OK		; конец цепочки кластеров -> директория пуста!
	MOV  A, M
	ORA  A
	JZ	FRD_OK		; 00h (конец каталога) -> директория пуста!
	CPI  0E5h
	JZ	FRD_CK		; E5h (удалённая запись) -> пропускаем
	CPI  '.'
	JZ	FRD_CK		; "." или ".." -> пропускаем
	; Найдена живая запись (файл, подкаталог или LFN) -> директория НЕ пуста!
	POP  D
	POP  B
	POP  H
	STC
	RET
;
FRD_OK:	POP  D			; DE = FstClusLO удаляемой директории
	POP  B			; B = старый DIRSEC+2, C = старый DIRREC
	POP  H			; HL = старый DIRSEC
	SHLD	DIRSEC
	MOV  A, B
	STA	DIRSEC+2
	MOV  A, C
	STA	DIRREC
	JMP	FDL_OB		; удаляем запись из родителя и освобождаем кластеры в FAT!
;
; ====================================================
; Переименование предварительно открытого файла (после F_OPEN)
; Вход:  DE = ASCIIZ-строка с новым именем файла ("8.3")
; Выход: C=0 -- файл успешно переименован
;        C=1 -- неверное новое имя, имя занято или ошибка диска
; Примечание: позиция чтения (FPOSR) сбрасывается в 0,
;             хэндл приводится к состоянию "после F_OPEN"
; ====================================================
F_REN:	LDA	FATTR
	ANI	098h		; запрет: закрыт (FFh), изменён (80h), каталог (10h), метка (08h)
	STC
	RNZ			; >>> файл не открыт или это не обычный файл
	LXI  H, FNAMES		; FNAMES как временный буфер нового имени
	XRA  A			; режим 0 = строгое имя (* и ? запрещены)
	CALL	MK_83		; проверить и отформатировать -> 11 байтов в FNAMES
	RC			; >>> недопустимое имя (скан не запускался, хэндл не тронут)
	; Сохраняем координаты открытого файла (DIRSEC и DIRREC) --
	; их испортит сканирование каталога в FS_FNDF
	LHLD	DIRSEC
	PUSH H
	LDA	DIRSEC+2
	MOV  H, A
	LDA	DIRREC
	MOV  L, A
	PUSH H
	CALL	FS_FNDF		; новое имя занято? (DE = строка, парсится внутри)
	POP  B			; B = старый DIRSEC+2, C = старый DIRREC
	POP  H			; HL = старый DIRSEC
	; Восстанавливаем координаты ДО отсечения "занято":
	; POP/SHLD/STA/MOV флаги не трогают -- C от FS_FNDF жив
	SHLD	DIRSEC
	MOV  A, B
	STA	DIRSEC+2
	MOV  A, C
	STA	DIRREC
	CMC			; найдено (C=0) -> занято (C=1)
	JC	FRN_ER
	CALL	RDIRSC		; BUFDIR снова держит сектор записи файла
	JC	FRN_ER
	; Находим 32-байтную запись и пишем новое имя
	CALL	GETREC		; HL = адрес записи в BUFDIR
	PUSH H
	LXI  D, FNAMES		; DE = 11 байтов нового имени
	LXI  B, 11
	CALL	COPY		; новое имя поверх старого в BUFDIR
	CALL	WDIRSC		; сектор каталога на диск
	POP  B			; BC = адрес обновлённой записи (нужно для FRN_NM)
	JC	FRN_ER
	CALL	FRN_NM		; FNAME/FNAMES из новой записи
	XRA  A			; C=0 (успех) -- и падаем в реинициализацию
FRN_RS:	; Реинициализация хэндла в состояние "после F_OPEN":
	; выполняется на ВСЕХ путях, флаг C не трогает
	LHLD	FSTCLS
	SHLD	BNEXT		; скан затёр BNEXT -- на первый кластер файла
	LXI  H, 0
	SHLD	CURCLS		; сентинел "предыдущего кластера нет" (скан затёр!)
	SHLD	FBLEN		; BUFDIR держит каталог -- кэш данных файла чистим
	SHLD	FPOSR		; позиция чтения -> 0 (24 бита)
	SHLD	FPOSR+2
	MOV  A, H		; A=0 без XRA (XRA погасил бы C на пути успеха)
	STA	BLKLEN		; BLKLEN=0: FS_RDWR сам пересчитает BLKSEC от BNEXT
	RET
;
FRN_ER:	; Ошибка ("занято", RDIRSC, WDIRSC): имя файла на диске --
	; единственный источник СТАРОГО имени, FNAME/FNAMES затёрты сканом
	CALL	RDIRSC		; перечитываем сектор записи файла
	JC	FRN_SK		; двойная ошибка чтения -- имя не восстановить
	CALL	GETREC		; HL = адрес записи на диске -- старое имя
	MOV  B, H
	MOV  C, L
	CALL	FRN_NM		; FNAME/FNAMES -- снова старое имя
FRN_SK:	STC			; C=1
	JMP	FRN_RS
;
FRN_NM:	; Пересборка FNAME (11 б) и FNAMES ("8.3") из 11 байтов по адресу BC
	LXI  D, FNAME		; [FIX] приёмник 11-байтного имени!
	LXI  H, FNAMES
	MVI  A, 8
	CALL	L_NFCP
	MVI  M, '.'
	INX  H
	MVI  A, 3
	CALL	L_NFCP
	MVI  M, 0		; терминатор строки FNAMES
	RET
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
; ====================================================
; Перемещение позиции чтения в открытом файле (до 16 МБ / 24 бита)
; Вход:  (E)(HL) = новая 24-битная позиция от начала файла
; Выход: C=0 -- позиция установлена
;        C=1 -- ошибка (файл закрыт/изменён, позиция > FLEN или ошибка FAT)
; ====================================================
F_SEEK:	LDA	FATTR
	ANI	098h		; запрет для закрытого (FFh), изменённого (80h), каталога (10h), метки (08h)
	STC
	RNZ
	; Проверяем: (E)(HL) <= (FLENH)(FLEN)
	LDA	FLEN
	SUB  L
	LDA	FLEN+1
	SBB  H
	LDA	FLENH
	SBB  E
	RC			; новая позиция > длины файла -> C=1
	; Проверяем: новая позиция (E)(HL) >= текущей FPOSR?
	LDA	FPOSR
	MOV  C, A
	MOV  A, L
	SUB  C
	MOV  C, A		; C = delta.L
	LDA	FPOSR+1
	MOV  B, A
	MOV  A, H
	SBB  B
	MOV  B, A		; BC = delta.L16
	LDA	FPOSR+2
	MOV  D, A
	MOV  A, E
	SBB  D			; A = delta.H8, C=1 если target < FPOSR
	JNC	FSK_GO		; target >= FPOSR -> проматываем вперёд на (A)(BC) байт!
	; target < FPOSR -> сбрасываем файл в начало (0) и берём delta = target
	PUSH H
	PUSH D			; сохраняем E (старший байт target)
	LXI  H, 0
	SHLD	FPOSR
	SHLD	FPOSR+2
	SHLD	FBLEN
	MOV  A, L		; обнуляем A перед записью в BLKLEN
	STA	BLKLEN		; обнуляем счётчик секторов в кластере
	LHLD	FSTCLS
	SHLD	BNEXT		; начинаем с первого кластера файла
	POP  D			; E = delta.H8
	POP  B			; BC = delta.L16
	MOV  A, E		; (A)(BC) = delta
FSK_GO:	; Пропускаем (A)(BC) байт через F_READ в режиме "холостого чтения" (бит 6 FATTR)
	LXI  H, FATTR
	MOV  D, M
	MVI  M, 060h		; устанавливаем флаг пропуска (40h) + ARCHIVE (20h)
	PUSH D			; [исходный FATTR]
	MOV  E, A		; E = старший байт смещения (число блоков по 64 КБ)
FSK_LP:	MOV  A, E
	ORA  A
	JZ	FSK_LST		; осталось < 65536 байт
	PUSH B
	PUSH D
	LXI  B, 08000h		; проматываем по 32 КБ (дважды = 64 КБ)
	CALL	F_READ
	POP  D
	POP  B
	JC	FSK_ER
	PUSH B
	PUSH D
	LXI  B, 08000h
	CALL	F_READ
	POP  D
	POP  B
	JC	FSK_ER
	DCR  E
	JMP	FSK_LP
;
FSK_LST:CALL	F_READ		; дочитываем оставшиеся BC байт (0..65535)
FSK_ER:	POP  D			; D = исходный FATTR
	MOV  A, D
	STA	FATTR		; восстанавливаем FATTR (сбрасываем бит 6)
	RET			; флаг C сохранён из F_READ!
;
; ------------------------------------------------------------------------
; --- Запись FTIME:FDATE в поля WrtTime/WrtDate (+22..+25) записи [HL] ---
; Сохраняет HL (начало 32-байтной записи в BUFDIR)
;
SET_TM:	LDA	FDATE+1		; проверяем, задана ли дата (FDATE != 0)
	ORA  A
	RZ
	PUSH H
	LXI  D, 22		; смещение DIR_WrtTime (+22) и DIR_WrtDate (+24)
	DAD  D
	LXI  D, FTIME		; 4 байта: FTIME (2 б) + FDATE (2 б)
	CALL	COPY4
	POP  H
	RET
;
