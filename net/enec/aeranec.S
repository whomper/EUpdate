/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
|
| aeranec.S - AERANEC.STX, a STinG port driver for an EtherNEC or a
| NetUSBee: an RTL8019AS (a DP8390) in 8-bit mode on the cartridge port.
| A drop-in for ENEC.STX: the same port and driver name ("EtherNet"), the
| same cntrl codes and tables, set up the same way in STinG's CPX.
|
| What makes it faster than ENEC.STX:
|  - send: every datagram queued goes out in one poll (ENEC sends one), as
|    long as the poll has had less than SEND_TICKS of the 200 Hz clock;
|    the rest goes at the next poll. Small frames (ACKs, ARP) have a
|    transmit buffer of their own, so they are written while a big frame
|    is on the wire;
|  - receive: the whole ring is emptied each poll, each IP datagram built
|    straight from the card (movep.l: four bytes an instruction);
|  - the 68030's data cache is off only while the card is touched, and only
|    where _CPU says 68030.
| ARP as ENEC does it: a cache of 32, requests and answers. No checksum is
| worked out here: STinG's IP layer fills the header's and TCP/UDP theirs.
|
| The card: a read of $FA0000+reg*512 reads a register; a read of
| $FB0000+reg*512+val*2 writes val (the cartridge port can't write).
| Its 8 KB: a big transmit buffer at $40 (6 pages), a small one at $46
| (1 page), the receive ring $47-$5F (25 pages: four full frames).
|
| Interface: STinG's STX module conventions (Pure C cdecl: arguments on
| the stack, 16-bit ints as words, the result in d0; d0-d2/a0-a1 may be
| changed, the rest kept). Written fresh from STinG 1.26's headers.
|
| 68000 code, for every machine: built with m68k-linux-gnu-gcc -m68000.

	.text

| ---- the card -------------------------------------------------------------
RD	= 0xFA0000		| reads
WR	= 0xFB0000		| writes (by reading)
R_CR	= 0x00
R_PSTART = 0x01
R_PSTOP	= 0x02
R_BNRY	= 0x03
R_TPSR	= 0x04			| write; TSR when read
R_TBCR0	= 0x05
R_TBCR1	= 0x06
R_ISR	= 0x07
R_RSAR0	= 0x08
R_RSAR1	= 0x09
R_RBCR0	= 0x0a
R_RBCR1	= 0x0b
R_RCR	= 0x0c
R_TCR	= 0x0d
R_DCR	= 0x0e
R_IMR	= 0x0f
R_PAR0	= 0x01			| page 1
R_CURR	= 0x07			| page 1
R_MAR0	= 0x08			| page 1
R_DATA	= 0x10
R_RESET	= 0x1f

CR_STOP	= 0x01
CR_START = 0x02
CR_TXP	= 0x04
CR_RREAD = 0x08
CR_RWRITE = 0x10
CR_NODMA = 0x20
CR_PAGE1 = 0x40

ISR_PRX	= 0x01
ISR_PTX	= 0x02
ISR_RXE	= 0x04
ISR_TXE	= 0x08
ISR_OVW	= 0x10
ISR_RDC	= 0x40
ISR_RST	= 0x80

TX_BIG	= 0x40
TX_SMALL = 0x46
RX_START = 0x47
RX_STOP	= 0x60

SEND_TICKS = 2			| a poll sends until it has had 10 ms
RECV_TICKS = 4			| and empties the ring for up to 20 ms

| the card's registers: a5 reads, a4 writes, a3 writes the data port, a2
| reads it
	.macro	getr reg, dst
	move.b	(\reg)*512(%a5),\dst
	.endm
	.macro	putc reg, val
	tst.b	((\reg)*512+((\val)&0xff)*2)(%a4)
	.endm
| a value in a data register (its low byte); d7 and a1 changed
	.macro	putd reg, dreg
	moveq	#0,%d7
	move.b	\dreg,%d7
	add.w	%d7,%d7
	lea	(\reg)*512(%a4),%a1
	tst.b	(%a1,%d7.w)
	.endm

| ---- STinG's structures (Pure C, word aligned) -----------------------------
P_NAME	= 0
P_TYPE	= 4
P_ACTIVE = 6
P_FLAGS	= 8
P_IP	= 12
P_MASK	= 16
P_MTU	= 20
P_MAXMTU = 22
P_SDDATA = 24
P_SEND	= 28
P_RCVDATA = 32
P_RECEIVE = 36
P_DROPPED = 40
P_DRIVER = 42
P_NEXT	= 46
P_SIZE	= 50

D_NEXT	= 30
D_BASEPAGE = 34

G_VHL	= 0			| IP_DGRAM: the header
G_LENGTH = 2
G_DEST	= 16
G_OPTIONS = 20
G_OPTLEN = 24
G_DATA	= 26
G_DATALEN = 30
G_TIMEOUT = 32
G_GATEWAY = 36
G_RECVD	= 40
G_NEXT	= 44
G_SIZE	= 48

T_KRMALLOC = 12			| TPL
T_KRFREE = 16
X_CHECK_TTL = 16		| STX
X_QUERY_CHAINS = 28
X_IP_DISCARD = 44

HZ200	= 0x4ba
COOKIES	= 0x5a0
TCDR	= 0xfa23		| MFP timer C's count (192 a 200 Hz tick), as .w

| ---- the start: STinG runs us with "STinG_Load" -----------------------------
	.globl	_start
_start:
	move.l	4(%sp),%a0
	move.l	%a0,basepage
	lea	128(%a0),%a1		| the command line: a length, then the text
	lea	load_word(%pc),%a2
	moveq	#0,%d0
	move.b	(%a1)+,%d0
	cmp.w	#10,%d0
	bne	not_sting
	moveq	#9,%d0
1:	cmpm.b	(%a1)+,(%a2)+
	dbne	%d0,1b
	bne	not_sting

	pea	probe(%pc)		| the card, the cookies
	move.w	#38,-(%sp)		| Supexec
	trap	#14
	addq.l	#6,%sp
	tst.l	%d0
	bne	no_card
	move.l	sting_cookie,%d0
	beq	no_sting
	move.l	%d0,%a3
	lea	stik_magic(%pc),%a1	| "STiKmagic"
	move.l	%a3,%a0
	moveq	#9,%d0
1:	cmpm.b	(%a0)+,(%a1)+
	dbne	%d0,1b
	bne	no_sting

	move.l	10(%a3),%a3		| get_dftab
	pea	tpl_name(%pc)
	jsr	(%a3)
	addq.l	#4,%sp
	move.l	%d0,tpl
	beq	no_sting
	pea	stx_name(%pc)
	jsr	(%a3)
	addq.l	#4,%sp
	move.l	%d0,stx
	beq	no_sting

	clr.l	-(%sp)			| query_chains(&ports, &drivers, NULL)
	pea	chain_drivers
	pea	chain_ports
	move.l	%d0,%a0
	move.l	X_QUERY_CHAINS(%a0),%a0
	jsr	(%a0)
	lea	12(%sp),%sp
	move.l	basepage,%d0
	lea	my_driver,%a2
	move.l	%d0,D_BASEPAGE(%a2)
	lea	my_port,%a1
	move.l	%a2,P_DRIVER(%a1)
	move.l	chain_ports,%d0		| our port at the end of the chain
	beq.s	3f
2:	move.l	%d0,%a0
	move.l	P_NEXT(%a0),%d0
	bne.s	2b
	move.l	%a1,P_NEXT(%a0)
3:	move.l	chain_drivers,%d0	| our driver at the end of its chain
	beq.s	7f
5:	move.l	%d0,%a0
	move.l	D_NEXT(%a0),%d0
	bne.s	5b
	move.l	%a2,D_NEXT(%a0)
7:	move.l	basepage,%a0		| stay: up to the end of the BSS
	move.l	24(%a0),%d0
	add.l	28(%a0),%d0
	sub.l	%a0,%d0
	clr.w	-(%sp)
	move.l	%d0,-(%sp)
	move.w	#0x31,-(%sp)		| Ptermres
	trap	#1

not_sting:
	pea	msg_run(%pc)
	bra.s	say_quit
no_card:
	pea	msg_card(%pc)
	bra.s	say_quit
no_sting:
	pea	msg_sting(%pc)
say_quit:
	move.w	#9,-(%sp)		| Cconws
	trap	#1
	addq.l	#6,%sp
	move.w	#-1,-(%sp)
	move.w	#0x4c,-(%sp)		| Pterm
	trap	#1

| (supervisor) the cookies, then the card reset and its PROM read:
| d0 0 with the card's address in my_mac, else -1
probe:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	move.l	COOKIES,%d0
	beq.s	4f
	move.l	%d0,%a0
1:	move.l	(%a0)+,%d0
	beq.s	4f
	move.l	(%a0)+,%d1
	cmp.l	#0x5354694b,%d0		| 'STiK'
	bne.s	2f
	move.l	%d1,sting_cookie
2:	cmp.l	#0x5f435055,%d0		| '_CPU'
	bne.s	1b
	cmp.l	#30,%d1
	seq	cpu030
	bra.s	1b
4:	move.l	0x8,old_buserr		| no card on the bus: a bus error, not bombs
	move.l	#probe_buserr,0x8
	move.l	%sp,probe_sp
	bsr	card_regs
	bsr	cache_off
	bsr	card_reset
	tst.w	%d0
	bne.s	9f
	moveq	#-1,%d0			| a DP8390's command register reads back
	putc	R_CR, CR_NODMA+CR_STOP	| (an empty port reads all ones)
	getr	R_CR, %d1
	cmp.b	#CR_NODMA+CR_STOP,%d1
	bne.s	9f
	putc	R_CR, CR_NODMA+CR_PAGE1+CR_STOP
	getr	R_CR, %d1
	cmp.b	#CR_NODMA+CR_PAGE1+CR_STOP,%d1
	bne.s	9f
	putc	R_CR, CR_NODMA+CR_STOP
	putc	R_DCR, 0x48		| bytes, FIFO at 8
	putc	R_RBCR0, 0
	putc	R_RBCR1, 0
	putc	R_IMR, 0
	putc	R_ISR, 0xff
	putc	R_RCR, 0x20		| monitor
	putc	R_TCR, 0x02		| loopback
	putc	R_RBCR0, 32
	putc	R_RBCR1, 0
	putc	R_RSAR0, 0
	putc	R_RSAR1, 0
	putc	R_CR, CR_RREAD+CR_START
	lea	my_mac,%a0		| the PROM has each byte twice
	moveq	#5,%d1
5:	move.b	(%a2),(%a0)+
	tst.b	(%a2)
	dbra	%d1,5b
	moveq	#19,%d1
6:	tst.b	(%a2)
	dbra	%d1,6b
	putc	R_CR, CR_NODMA+CR_START
	putc	R_ISR, ISR_RDC
	putc	R_CR, CR_NODMA+CR_STOP
	moveq	#0,%d0
9:	move.l	old_buserr,0x8
	bsr	cache_on
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts
probe_buserr:
	move.l	probe_sp,%sp		| (the exception's frame dropped)
	moveq	#-1,%d0
	bra.s	9b

| the reset: d0 0 when the card said so, -1 when nothing answered
card_reset:
	getr	R_RESET, %d1
	putd	R_RESET, %d1
	move.w	#20000,%d1
1:	getr	R_ISR, %d0
	btst	#7,%d0
	bne.s	2f
	dbra	%d1,1b
	moveq	#-1,%d0
	rts
2:	putc	R_ISR, 0xff
	moveq	#0,%d0
	rts

card_regs:
	lea	RD,%a5
	lea	WR,%a4
	lea	WR+R_DATA*512,%a3
	lea	RD+R_DATA*512,%a2
	rts

| the 68030's data cache off while the card is touched (supervisor); its
| CACR kept in cacr_saved. With the cache off, writes to memory don't reach
| it, so it is emptied when it goes back on
cache_off:
	tst.b	cpu030
	beq.s	1f
	.word	0x4e7a,0x0002		| movec cacr,d0
	move.l	%d0,cacr_saved
	and.w	#0xfeff,%d0		| ED off
	.word	0x4e7b,0x0002		| movec d0,cacr
1:	rts
cache_on:
	tst.b	cpu030
	beq.s	1f
	move.l	%d0,-(%sp)
	move.l	cacr_saved,%d0		| back on, emptied: what was written meanwhile
	or.w	#0x0800,%d0		| missed the cache (CD)
	.word	0x4e7b,0x0002		| movec d0,cacr
	move.l	(%sp)+,%d0
1:	rts

| the time in 1/38400 s (the 200 Hz count and timer C's), d0
now:
	move.l	%d2,-(%sp)
1:	move.l	HZ200,%d1
	moveq	#0,%d0
	move.b	(TCDR).w,%d0
	cmp.l	HZ200,%d1
	bne.s	1b
	neg.w	%d0
	add.w	#192,%d0
	move.l	%d1,%d2			| the count * 192
	lsl.l	#7,%d1
	lsl.l	#6,%d2
	add.l	%d2,%d1
	add.l	%d1,%d0
	move.l	(%sp)+,%d2
	rts

| ---- set_state(PORT *port, int16 state) ------------------------------------
my_set_state:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	lea	my_port,%a0
	cmp.l	48(%sp),%a0
	bne	ss_no
	tst.w	52(%sp)
	beq.s	ss_off
	bsr	arp_init
	pea	card_open(%pc)
	move.w	#38,-(%sp)
	trap	#14
	addq.l	#6,%sp
	bra.s	ss_yes
ss_off:
	pea	card_close(%pc)
	move.w	#38,-(%sp)
	trap	#14
	addq.l	#6,%sp
	lea	my_port+P_SEND,%a2
	bsr	deplete
	lea	my_port+P_RECEIVE,%a2
	bsr	deplete
ss_yes:
	moveq	#1,%d0
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts
ss_no:
	moveq	#0,%d0
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts

| every datagram of a queue (a2 its head) given back to STinG
deplete:
	move.l	(%a2),%d0
	beq.s	2f
	move.l	%d0,%a0
	move.l	G_NEXT(%a0),(%a2)
	bsr	discard
	bra.s	deplete
2:	rts

| IP_discard(a0, TRUE)
discard:
	move.w	#1,-(%sp)
	move.l	%a0,-(%sp)
	move.l	stx,%a0
	move.l	X_IP_DISCARD(%a0),%a0
	jsr	(%a0)
	addq.l	#6,%sp
	rts

| (supervisor) the card on: the ring, our address, broadcasts taken
card_open:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	bsr	card_regs
	bsr	cache_off
	bsr	card_reset
	putc	R_CR, CR_NODMA+CR_STOP
	putc	R_DCR, 0x48
	putc	R_RBCR0, 0
	putc	R_RBCR1, 0
	putc	R_RCR, 0x20
	putc	R_TCR, 0x02
	putc	R_TPSR, TX_BIG
	putc	R_PSTART, RX_START
	putc	R_BNRY, RX_START
	putc	R_PSTOP, RX_STOP
	putc	R_ISR, 0xff
	putc	R_IMR, 0
	putc	R_CR, CR_NODMA+CR_PAGE1+CR_STOP
	lea	my_mac,%a0
	move.b	(%a0)+,%d1
	putd	R_PAR0, %d1
	move.b	(%a0)+,%d1
	putd	R_PAR0+1, %d1
	move.b	(%a0)+,%d1
	putd	R_PAR0+2, %d1
	move.b	(%a0)+,%d1
	putd	R_PAR0+3, %d1
	move.b	(%a0)+,%d1
	putd	R_PAR0+4, %d1
	move.b	(%a0)+,%d1
	putd	R_PAR0+5, %d1
	putc	R_MAR0, 0
	putc	R_MAR0+1, 0
	putc	R_MAR0+2, 0
	putc	R_MAR0+3, 0
	putc	R_MAR0+4, 0
	putc	R_MAR0+5, 0
	putc	R_MAR0+6, 0
	putc	R_MAR0+7, 0
	putc	R_CURR, RX_START+1
	putc	R_CR, CR_NODMA+CR_STOP
	move.b	#RX_START+1,next_pkt
	putc	R_ISR, 0xff
	putc	R_CR, CR_NODMA+CR_START
	putc	R_TCR, 0x00
	putc	R_RCR, 0x04		| broadcasts too
	clr.b	tx_busy
	clr.w	wait_arp
	clr.b	arp_due
	st	card_up
	bsr	cache_on
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts

card_close:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	bsr	card_regs
	bsr	cache_off
	putc	R_CR, CR_NODMA+CR_STOP
	sf	card_up
	bsr	cache_on
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts

| ---- cntrl(PORT *port, uint32 arg, int16 code) ------------------------------
my_cntrl:
	lea	my_port,%a0
	cmp.l	4(%sp),%a0
	bne	cn_param
	move.l	8(%sp),%a1		| arg
	move.w	12(%sp),%d1		| code
	cmp.w	#0x454e,%d1		| 'EN' the MAC address
	bne.s	1f
	lea	my_mac,%a0
	move.b	(%a0)+,(%a1)+
	move.b	(%a0)+,(%a1)+
	move.b	(%a0)+,(%a1)+
	move.b	(%a0)+,(%a1)+
	move.b	(%a0)+,(%a1)+
	move.b	(%a0)+,(%a1)+
	bra.s	cn_ok
1:	cmp.w	#0x4551,%d1		| 'EQ' the hardware we can be
	bne.s	2f
	move.l	#supp_hw,(%a1)
	bra.s	cn_ok
2:	cmp.w	#0x4554,%d1		| 'ET' set the type
	bne.s	3f
	move.w	10(%sp),%d0
	and.w	#7,%d0
	move.w	%d0,hw_type
	bra.s	cn_ok
3:	cmp.w	#0x4555,%d1		| 'EU' get it
	bne.s	4f
	move.w	hw_type,(%a1)
	bra.s	cn_ok
4:	cmp.w	#0x4553,%d1		| 'ES' the statistics (ENEC's table)
	bne.s	5f
	move.l	#stats,(%a1)
	bra.s	cn_ok
5:	cmp.w	#0x4541,%d1		| 'EA' the ARP cache (ENEC's table)
	bne.s	6f
	move.l	#arp_n,(%a1)
	bra.s	cn_ok
6:	cmp.w	#0x4154,%d1		| 'AT' our own times (AERANEC only)
	bne	cn_fnavail
	lea	at_block,%a0
	moveq	#AT_LONGS-1,%d0
7:	move.l	(%a0)+,(%a1)+
	dbra	%d0,7b
cn_ok:
	moveq	#0,%d0
	rts
cn_param:
	moveq	#-30,%d0		| E_PARAMETER
	rts
cn_fnavail:
	moveq	#-32,%d0		| E_FNAVAIL
	rts

| ---- receive(PORT *port): the ring emptied ---------------------------------
my_receive:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	lea	my_port,%a6
	cmp.l	48(%sp),%a6
	bne	rx_quit
	tst.w	P_ACTIVE(%a6)
	beq	rx_quit
	tst.b	card_up
	beq	rx_quit
	bsr	now
	move.l	%d0,t_enter
	addq.l	#1,at_rx_calls
	bsr	card_regs
	bsr	cache_off
	move.l	HZ200,d_start

	getr	R_ISR, %d0
	btst	#4,%d0			| overrun?
	beq.s	rx_next
	bsr	overrun
rx_next:
	move.l	HZ200,%d0
	sub.l	d_start,%d0
	cmp.l	#RECV_TICKS,%d0
	bcc	rx_done
	putc	R_CR, CR_NODMA+CR_PAGE1+CR_START
	getr	R_CURR, %d0
	putc	R_CR, CR_NODMA+CR_START
	cmp.b	next_pkt,%d0
	beq	rx_done
	| the 8390's header: status, next page, count (with the CRC)
	putc	R_RBCR0, 4
	putc	R_RBCR1, 0
	putc	R_RSAR0, 0
	move.b	next_pkt,%d1
	putd	R_RSAR1, %d1
	putc	R_CR, CR_RREAD+CR_START
	movep.l	0(%a2),%d4		| status.next.countlo.counthi
	move.w	%d4,%d5
	rol.w	#8,%d5			| d5 = the count
	swap	%d4			| d4.b = next, d4 hi = status
	putc	R_CR, CR_NODMA+CR_START
	putc	R_ISR, ISR_RDC
	cmp.b	#RX_START,%d4
	bcs	rx_bad
	cmp.b	#RX_STOP,%d4
	bcc	rx_bad
	cmp.w	#64,%d5
	bcs	rx_bad
	cmp.w	#1518,%d5
	bhi	rx_bad
	| the frame, after the header: dest, source, type, then the rest
	move.w	%d5,%d6
	sub.w	#4+14,%d6		| d6 = the bytes after the Ethernet header
	move.w	%d5,%d1
	subq.w	#4,%d1			| (no CRC)
	putd	R_RBCR0, %d1
	lsr.w	#8,%d1
	putd	R_RBCR1, %d1
	putc	R_RSAR0, 4
	move.b	next_pkt,%d1
	putd	R_RSAR1, %d1
	putc	R_CR, CR_RREAD+CR_START
	movep.l	0(%a2),%d0		| the two addresses: not wanted
	movep.l	0(%a2),%d0
	movep.l	0(%a2),%d0
	movep.w	0(%a2),%d0		| the type
	cmp.w	#0x0800,%d0
	bne.s	1f
	bsr	rx_ip
	bra.s	2f
1:	cmp.w	#0x0806,%d0
	bne.s	2f
	bsr	rx_arp
2:	putc	R_CR, CR_NODMA+CR_START
	putc	R_ISR, ISR_RDC
	addq.w	#1,st_rx_packets
	addq.l	#1,at_frames_in
	move.b	%d4,next_pkt		| the ring past it
	move.b	%d4,%d1
	subq.b	#1,%d1
	cmp.b	#RX_START,%d1
	bcc.s	3f
	moveq	#RX_STOP-1,%d1
3:	putd	R_BNRY, %d1
	bra	rx_next

rx_bad:					| the ring's pointers lost: start it again
	addq.w	#1,st_rx_errors
	addq.w	#1,st_rx_frame_errors
	putc	R_CR, CR_NODMA+CR_PAGE1+CR_START
	getr	R_CURR, %d1
	putc	R_CR, CR_NODMA+CR_START
	move.b	%d1,next_pkt
	subq.b	#1,%d1
	cmp.b	#RX_START,%d1
	bcc.s	1f
	moveq	#RX_STOP-1,%d1
1:	putd	R_BNRY, %d1
rx_done:
	getr	R_ISR, %d0		| the receive bits acknowledged
	and.b	#ISR_PRX+ISR_RXE,%d0
	beq.s	1f
	putd	R_ISR, %d0
1:	bsr	cache_on
	bsr	now
	sub.l	t_enter,%d0
	add.l	%d0,at_rx_time
rx_quit:
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts

| an overrun: the DP8390's way out (stop, loopback, the ring emptied)
overrun:
	addq.w	#1,st_rx_over_errors
	addq.l	#1,at_lost
	getr	R_CR, %d3		| was a frame going out?
	putc	R_CR, CR_NODMA+CR_STOP
	move.w	#2000,%d1
1:	getr	R_ISR, %d0
	btst	#7,%d0
	dbne	%d1,1b
	putc	R_RBCR0, 0
	putc	R_RBCR1, 0
	moveq	#0,%d2
	btst	#2,%d3
	beq.s	2f
	getr	R_ISR, %d0
	and.b	#ISR_PTX+ISR_TXE,%d0
	seq	%d2			| it was, and didn't finish: again after
2:	putc	R_TCR, 0x02
	putc	R_CR, CR_NODMA+CR_START
	putc	R_CR, CR_NODMA+CR_PAGE1+CR_START
	getr	R_CURR, %d1
	putc	R_CR, CR_NODMA+CR_START
	move.b	%d1,next_pkt
	subq.b	#1,%d1
	cmp.b	#RX_START,%d1
	bcc.s	3f
	moveq	#RX_STOP-1,%d1
3:	putd	R_BNRY, %d1
	putc	R_ISR, ISR_OVW
	putc	R_TCR, 0x00
	tst.b	%d2
	beq.s	4f
	putc	R_CR, CR_NODMA+CR_TXP+CR_START
4:	rts

| an IP datagram, d6 bytes of it on the card: into an IP_DGRAM on the
| receive queue (ENEC's checks)
rx_ip:
	cmp.w	#20,%d6
	bcs	ri_quit
	pea	G_SIZE
	bsr	krmalloc
	tst.l	%d0
	beq	ri_nomem
	move.l	%d0,%a6			| a6 the datagram
	move.l	%d0,%a0
	movep.l	0(%a2),%d0		| the header, 20 bytes
	move.l	%d0,(%a0)+
	movep.l	0(%a2),%d0
	move.l	%d0,(%a0)+
	movep.l	0(%a2),%d0
	move.l	%d0,(%a0)+
	movep.l	0(%a2),%d0
	move.l	%d0,(%a0)+
	movep.l	0(%a2),%d0
	move.l	%d0,(%a0)+
	clr.l	G_OPTIONS(%a6)
	clr.l	G_DATA(%a6)
	clr.l	G_NEXT(%a6)
	move.w	G_LENGTH(%a6),%d0
	cmp.w	%d6,%d0
	bhi	ri_free			| longer than the frame
	moveq	#0,%d3
	move.b	G_VHL(%a6),%d3
	and.w	#15,%d3
	lsl.w	#2,%d3			| d3 the header's length
	cmp.w	#20,%d3
	bcs	ri_free
	cmp.w	%d0,%d3
	bhi	ri_free
	move.w	%d3,%d1
	sub.w	#20,%d1
	move.w	%d1,G_OPTLEN(%a6)
	beq.s	2f
	ext.l	%d1
	move.l	%d1,-(%sp)
	bsr	krmalloc
	tst.l	%d0
	beq	ri_free
	move.l	%d0,G_OPTIONS(%a6)
	move.l	%d0,%a0
	move.w	G_OPTLEN(%a6),%d1
	lsr.w	#2,%d1
	subq.w	#1,%d1
1:	movep.l	0(%a2),%d0
	move.l	%d0,(%a0)+
	dbra	%d1,1b
2:	move.w	G_LENGTH(%a6),%d3
	moveq	#0,%d0
	move.b	G_VHL(%a6),%d0
	and.w	#15,%d0
	lsl.w	#2,%d0
	sub.w	%d0,%d3			| d3 the data's length
	move.w	%d3,G_DATALEN(%a6)
	moveq	#0,%d0
	move.w	%d3,%d0
	addq.w	#1,%d0
	and.w	#0xfffe,%d0
	bne.s	3f
	moveq	#2,%d0
3:	move.l	%d0,-(%sp)
	bsr	krmalloc
	tst.l	%d0
	beq	ri_free
	move.l	%d0,G_DATA(%a6)
	move.l	%d0,%a0
	bsr	card_in			| d3 bytes to a0
	move.l	a6_port,%a1
	move.l	%a1,G_RECVD(%a6)
	lea	P_RECEIVE(%a1),%a0	| on the end of the receive queue
4:	move.l	(%a0),%d0
	beq.s	5f
	move.l	%d0,%a0
	lea	G_NEXT(%a0),%a0
	bra.s	4b
5:	move.l	%a6,(%a0)
	moveq	#0,%d0
	move.w	G_LENGTH(%a6),%d0
	add.l	%d0,P_RCVDATA(%a1)
ri_quit:
	lea	my_port,%a6
	rts
ri_free:
	move.l	%a6,%a0			| what was taken given back
	move.l	G_OPTIONS(%a0),%d0
	beq.s	1f
	move.l	%d0,-(%sp)
	bsr	krfree
1:	move.l	G_DATA(%a6),%d0
	beq.s	2f
	move.l	%d0,-(%sp)
	bsr	krfree
2:	move.l	%a6,-(%sp)
	bsr	krfree
	addq.w	#1,st_rx_length_errors
ri_nomem:
	lea	my_port,%a6
	addq.w	#1,P_DROPPED(%a6)
	addq.w	#1,st_rx_dropped
	rts

a6_port:
	.long	my_port

| KRmalloc(the long on the stack): d0; the argument taken off
krmalloc:
	move.l	tpl,%a0
	move.l	T_KRMALLOC(%a0),%a0
	move.l	4(%sp),-(%sp)
	jsr	(%a0)
	addq.l	#4,%sp
	move.l	(%sp)+,%a0
	addq.l	#4,%sp
	jmp	(%a0)
krfree:
	move.l	tpl,%a0
	move.l	T_KRFREE(%a0),%a0
	move.l	4(%sp),-(%sp)
	jsr	(%a0)
	addq.l	#4,%sp
	move.l	(%sp)+,%a0
	addq.l	#4,%sp
	jmp	(%a0)

| d3 bytes from the card's data port to a0 (even): sixteen at a time
card_in:
	move.w	%d3,%d1
	lsr.w	#4,%d1
	bra.s	2f
1:	movep.l	0(%a2),%d0
	move.l	%d0,(%a0)+
	movep.l	0(%a2),%d0
	move.l	%d0,(%a0)+
	movep.l	0(%a2),%d0
	move.l	%d0,(%a0)+
	movep.l	0(%a2),%d0
	move.l	%d0,(%a0)+
2:	dbra	%d1,1b
	move.w	%d3,%d1
	and.w	#15,%d1
	bra.s	4f
3:	move.b	(%a2),(%a0)+
4:	dbra	%d1,3b
	rts

| an ARP frame: the 28 bytes read, then ENEC's rules
rx_arp:
	cmp.w	#28,%d6
	bcs	ra_quit
	lea	arp_in,%a0
	moveq	#28,%d3
	bsr	card_in
	lea	arp_in,%a0
	cmp.l	#0x00010800,(%a0)	| Ethernet, IP
	bne	ra_quit
	cmp.w	#0x0604,4(%a0)
	bne	ra_quit
	moveq	#28,%d0
	add.l	%d0,my_port+P_RCVDATA
	move.l	14(%a0),%d0		| the sender's IP
	bsr	arp_find
	move.l	%a1,%d2			| was it there?
	beq.s	1f
	lea	arp_in+8,%a0		| its address brought up to date
	move.l	(%a0)+,4(%a1)
	move.w	(%a0)+,8(%a1)
1:	lea	arp_in,%a0
	move.l	24(%a0),%d0		| for us?
	cmp.l	my_port+P_IP,%d0
	bne.s	ra_quit
	tst.l	%d2
	bne.s	2f
	move.l	14(%a0),%d0
	lea	8(%a0),%a1
	bsr	arp_enter
2:	lea	arp_in,%a0
	cmp.w	#2,6(%a0)		| an answer: we are done waiting
	bne.s	3f
	clr.w	wait_arp
	bra.s	ra_quit
3:	cmp.w	#1,6(%a0)		| a question: answer it at the send
	bne.s	ra_quit
	lea	arp_out,%a1
	move.l	8(%a0),(%a1)		| to the asker
	move.w	12(%a0),4(%a1)
	move.w	#2,20(%a1)		| an answer
	move.l	my_port+P_IP,28(%a1)
	move.l	8(%a0),32(%a1)
	move.w	12(%a0),36(%a1)
	move.l	14(%a0),38(%a1)
	st	arp_due
ra_quit:
	rts

| ---- the ARP cache: ENEC's table (count, filler, recent, 32 entries) ------
ARP_NUM = 32
A_IP	= 0
A_MAC	= 4
A_USED	= 10
A_SIZE	= 12

arp_init:
	lea	arp_tab,%a0
	move.w	#ARP_NUM*A_SIZE/2-1,%d0
1:	clr.w	(%a0)+
	dbra	%d0,1b
	move.l	#arp_tab,arp_recent
	lea	my_mac,%a0		| our address in the frames we make
	lea	arp_out,%a1
	move.l	(%a0),6(%a1)
	move.w	4(%a0),10(%a1)
	move.l	(%a0),22(%a1)
	move.w	4(%a0),26(%a1)
	lea	eth_hdr,%a1
	move.l	(%a0),6(%a1)
	move.w	4(%a0),10(%a1)
	rts

| d0 an IP: a1 its entry, or 0
arp_find:
	lea	arp_tab,%a1
	moveq	#ARP_NUM-1,%d1
1:	tst.w	A_USED(%a1)
	beq.s	2f
	cmp.l	A_IP(%a1),%d0
	beq.s	3f
2:	lea	A_SIZE(%a1),%a1
	dbra	%d1,1b
	sub.l	%a1,%a1
3:	rts

| d0 an IP, a1 its 6-byte address: into the next entry round the table
arp_enter:
	move.l	arp_recent,%a0
	move.l	%d0,A_IP(%a0)
	move.l	(%a1)+,A_MAC(%a0)
	move.w	(%a1)+,A_MAC+4(%a0)
	move.w	#1,A_USED(%a0)
	lea	A_SIZE(%a0),%a0
	cmp.l	#arp_tab+ARP_NUM*A_SIZE,%a0
	bcs.s	1f
	lea	arp_tab,%a0
1:	move.l	%a0,arp_recent
	rts

| ---- send(PORT *port): every datagram queued, within SEND_TICKS -----------
my_send:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	lea	my_port,%a6
	cmp.l	48(%sp),%a6
	bne	tx_quit
	tst.b	card_up
	beq	tx_quit
	bsr	now
	move.l	%d0,t_enter
	addq.l	#1,at_tx_calls
	bsr	card_regs
	bsr	cache_off
	move.l	HZ200,d_start
	clr.w	sent_now
	tst.b	arp_due			| an ARP answer first
	beq.s	tx_next
	lea	arp_out,%a0
	bsr	tx_arp
	sf	arp_due
tx_next:
	tst.w	P_ACTIVE(%a6)
	beq	tx_done
	move.l	P_SEND(%a6),%d0
	beq	tx_done
	move.l	HZ200,%d1
	sub.l	d_start,%d1
	cmp.l	#SEND_TICKS,%d1
	bcc	tx_done
	move.l	%d0,%a5			| (a5 again below)
	move.l	%d0,-(%sp)		| check_dgram_ttl: too old is thrown away
	move.l	stx,%a0
	move.l	X_CHECK_TTL(%a0),%a0
	move.l	G_NEXT(%a5),%d3
	jsr	(%a0)
	addq.l	#4,%sp
	lea	RD,%a5
	tst.w	%d0
	beq.s	1f
	move.l	%d3,P_SEND(%a6)
	bra	tx_next
1:	move.l	P_SEND(%a6),%a3		| a3 the datagram (the data port's a3 back later)
	move.l	P_MASK(%a6),%d1
	move.l	P_IP(%a6),%d2
	and.l	%d1,%d2			| our network
	move.l	G_DEST(%a3),%d4
	move.l	%d4,%d0
	and.l	%d1,%d0
	cmp.l	%d2,%d0
	beq.s	3f			| on it: straight there
	move.l	G_GATEWAY(%a3),%d4
	move.l	%d4,%d0
	and.l	%d1,%d0
	cmp.l	%d2,%d0
	beq.s	3f			| else through the gateway
	move.l	G_NEXT(%a3),P_SEND(%a6)	| else nowhere
	move.l	%a3,%a0
	bsr	discard
	addq.w	#1,P_DROPPED(%a6)
	addq.w	#1,st_tx_dropped
	bra	tx_next
3:	lea	eth_hdr,%a0
	move.l	G_DEST(%a3),%d0		| a broadcast?
	not.l	%d1
	and.l	%d1,%d0
	cmp.l	%d1,%d0
	bne.s	4f
	moveq	#-1,%d0
	move.l	%d0,(%a0)
	move.w	%d0,4(%a0)
	bra.s	6f
4:	move.l	%d4,%d0
	bsr	arp_find
	move.l	%a1,%d0
	beq.s	5f
	move.l	A_MAC(%a1),(%a0)
	move.w	A_MAC+4(%a1),4(%a0)
	bra.s	6f
5:	tst.w	wait_arp		| not known: ask (once in 200 polls)
	beq.s	51f
	subq.w	#1,wait_arp
	bra	tx_done
51:	lea	arp_out,%a0
	moveq	#-1,%d0
	move.l	%d0,(%a0)
	move.w	%d0,4(%a0)
	move.w	#1,20(%a0)
	move.l	P_IP(%a6),28(%a0)
	clr.l	32(%a0)
	clr.w	36(%a0)
	move.l	%d4,38(%a0)
	bsr	tx_arp
	moveq	#60,%d0
	add.l	%d0,P_SDDATA(%a6)
	move.w	#200,wait_arp
	bra	tx_done
6:	bsr	tx_ip			| a3 the datagram
	move.l	G_NEXT(%a3),P_SEND(%a6)
	move.l	%a3,%a0
	bsr	discard
	addq.w	#1,sent_now
	bra	tx_next
tx_done:
	move.w	sent_now,%d0
	cmp.w	at_most+2,%d0
	bls.s	1f
	move.w	%d0,at_most+2
1:	bsr	cache_on
	bsr	now
	sub.l	t_enter,%d0
	add.l	%d0,at_tx_time
tx_quit:
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts

| the transmitter free (it is quick: 1.2 ms for the longest frame)
tx_wait:
	tst.b	tx_busy
	beq.s	2f
	move.w	#30000,%d1
1:	getr	R_CR, %d0
	btst	#2,%d0
	dbeq	%d1,1b
	sub.w	#30000,%d1
	neg.w	%d1
	ext.l	%d1
	add.l	%d1,at_tx_spins
	putc	R_ISR, ISR_PTX+ISR_TXE
	sf	tx_busy
2:	rts

| a remote write of d5 bytes at page d2: started
dma_out:
	putd	R_RBCR0, %d5
	move.w	%d5,%d1
	lsr.w	#8,%d1
	putd	R_RBCR1, %d1
	putc	R_RSAR0, 0
	putd	R_RSAR1, %d2
	putc	R_CR, CR_RWRITE+CR_START
	rts

| the remote write done, then the frame (d5 bytes, page d2) on the wire
dma_end_send:
	move.w	#2000,%d1		| the last byte in
1:	getr	R_ISR, %d0
	btst	#6,%d0
	dbne	%d1,1b
	bne.s	2f
	addq.l	#1,at_rdc_late
2:	putc	R_ISR, ISR_RDC
	bsr	tx_wait
	putd	R_TPSR, %d2
	putd	R_TBCR0, %d5
	move.w	%d5,%d1
	lsr.w	#8,%d1
	putd	R_TBCR1, %d1
	putc	R_CR, CR_NODMA+CR_TXP+CR_START
	st	tx_busy
	move.b	%d2,tx_page
	addq.w	#1,st_tx_packets
	addq.l	#1,at_frames_out
	rts

| a 60-byte ARP frame (a0) through the small buffer
tx_arp:
	move.l	%a0,%a6
	bsr	small_free
	moveq	#TX_SMALL,%d2
	moveq	#60,%d5
	bsr	dma_out
	moveq	#59,%d6
	lea	WR+R_DATA*512,%a3
1:	moveq	#0,%d1
	move.b	(%a6)+,%d1
	add.w	%d1,%d1
	tst.b	(%a3,%d1.w)
	dbra	%d6,1b
	bsr	dma_end_send
	lea	my_port,%a6
	rts

| the small buffer not on the wire
small_free:
	tst.b	tx_busy
	beq.s	1f
	cmp.b	#TX_SMALL,tx_page
	bne.s	1f
	bsr	tx_wait
1:	rts

| the datagram a3 as a frame: eth_hdr, its header, options and data, to
| at least 60 bytes; small ones through the small buffer, the rest the big
tx_ip:
	moveq	#14+20,%d5
	add.w	G_OPTLEN(%a3),%d5
	move.w	%d5,%d6			| d6 the header part
	add.w	G_DATALEN(%a3),%d5
	moveq	#0,%d7
	cmp.w	#60,%d5
	bcc.s	1f
	moveq	#60,%d7
	sub.w	%d5,%d7			| d7 bytes of padding
	moveq	#60,%d5
1:	move.l	%d5,%d0
	ext.l	%d0
	add.l	%d0,P_SDDATA(%a6)
	cmp.w	#256,%d5
	bhi.s	2f
	bsr	small_free
	moveq	#TX_SMALL,%d2
	bra.s	3f
2:	tst.b	tx_busy			| the big buffer: not while it goes out
	beq.s	21f
	cmp.b	#TX_BIG,tx_page
	bne.s	21f
	bsr	tx_wait
21:	moveq	#TX_BIG,%d2
3:	move.w	%d7,-(%sp)
	bsr	dma_out
	move.l	%a3,-(%sp)
	lea	WR+R_DATA*512,%a3
	lea	eth_hdr,%a0
	moveq	#14,%d3
	bsr	card_out
	move.l	(%sp),%a0		| the IP header
	moveq	#20,%d3
	bsr	card_out
	move.l	(%sp),%a1
	move.w	G_OPTLEN(%a1),%d3
	beq.s	4f
	move.l	G_OPTIONS(%a1),%a0
	bsr	card_out
4:	move.l	(%sp),%a1
	move.w	G_DATALEN(%a1),%d3
	beq.s	5f
	move.l	G_DATA(%a1),%a0
	bsr	card_out
5:	move.l	(%sp)+,%a0		| (the datagram, for the caller)
	move.w	(%sp)+,%d7
	bra.s	7f
6:	tst.b	(%a3)			| the padding: zeros
7:	dbra	%d7,6b
	move.l	%a0,-(%sp)
	bsr	dma_end_send
	move.l	(%sp)+,%a3
	rts

| d3 bytes from a0 to the card's data port (a3): eight at a time
card_out:
	move.w	%d3,%d4
	lsr.w	#3,%d4
	bra.s	2f
1:	.rept	8
	moveq	#0,%d1
	move.b	(%a0)+,%d1
	add.w	%d1,%d1
	tst.b	(%a3,%d1.w)
	.endr
2:	dbra	%d4,1b
	and.w	#7,%d3
	bra.s	4f
3:	moveq	#0,%d1
	move.b	(%a0)+,%d1
	add.w	%d1,%d1
	tst.b	(%a3,%d1.w)
4:	dbra	%d3,3b
	rts

| ---- constants -------------------------------------------------------------
load_word:	.ascii	"STinG_Load"
stik_magic:	.asciz	"STiKmagic"
tpl_name:	.asciz	"TRANSPORT_TCPIP"
stx_name:	.asciz	"MODULE_LAYER"
msg_run:	.asciz	"AERANEC.STX: a STinG module, loaded by STinG.\r\n"
msg_card:	.asciz	"AERANEC.STX: no EtherNEC or NetUSBee answers on the cartridge port.\r\n"
msg_sting:	.asciz	"AERANEC.STX: STinG not found.\r\n"
s_name:		.asciz	"EtherNet"
s_version:	.asciz	"01.00"
s_author:	.asciz	"AERA | Erez Yaary"
s_none:		.asciz	"No selection"
s_ne2000:	.asciz	"NE2000"
	.even

	.data
	.even
my_port:
	.long	s_name			| name
	.word	3			| type L_SER_BUS
	.word	0			| active
	.long	0			| flags
	.long	0xffffffff		| ip_addr
	.long	0xffffffff		| sub_mask
	.word	1500, 1500		| mtu, max_mtu
	.long	0, 0, 0, 0		| stat_sd_data, send, stat_rcv_data, receive
	.word	0			| stat_dropped
	.long	0, 0			| driver, next
my_driver:
	.long	my_set_state, my_cntrl, my_send, my_receive
	.long	s_name, s_version
	.word	((2026-1980)<<9)|(12<<5)|6
	.long	s_author
	.long	0, 0			| next, basepage
supp_hw:
	.long	s_none, s_ne2000, 0
hw_type:
	.word	-1
eth_hdr:				| the Ethernet header of each IP frame
	.byte	0,0,0,0,0,0, 0,0,0,0,0,0, 0x08,0x00
arp_out:				| the ARP frame we send (60 bytes)
	.byte	0,0,0,0,0,0, 0,0,0,0,0,0, 0x08,0x06
	.word	1, 0x0800
	.byte	6, 4
	.word	1
	.byte	0,0,0,0,0,0
	.long	0
	.byte	0,0,0,0,0,0
	.long	0
	.space	18
| ENEC's ARP table ('EA' points here)
arp_n:		.word	ARP_NUM
		.word	0
arp_recent:	.long	0
arp_tab:	.space	ARP_NUM*A_SIZE

	.bss
	.even
basepage:	.space	4
sting_cookie:	.space	4
tpl:		.space	4
stx:		.space	4
chain_ports:	.space	4
chain_drivers:	.space	4
cacr_saved:	.space	4
old_buserr:	.space	4
probe_sp:	.space	4
d_start:	.space	4
t_enter:	.space	4
my_mac:		.space	6
sent_now:	.space	2
wait_arp:	.space	2
arp_in:		.space	28
| ENEC's statistics table ('ES')
stats:
st_rx_packets:	.space	2
st_tx_packets:	.space	2
st_rx_errors:	.space	2
st_tx_errors:	.space	2
st_rx_dropped:	.space	2
st_tx_dropped:	.space	2
st_multicast:	.space	2
st_collisions:	.space	2
st_rx_length_errors: .space 2
st_rx_over_errors: .space 2
st_rx_crc_errors: .space 2
st_rx_frame_errors: .space 2
		.space	2*7
| our times ('AT'): calls and 1/38400 s, frames, the most sent in one poll
at_block:
at_rx_calls:	.space	4
at_rx_time:	.space	4
at_tx_calls:	.space	4
at_tx_time:	.space	4
at_frames_in:	.space	4
at_frames_out:	.space	4
at_most:	.space	4
at_lost:	.space	4
at_rdc_late:	.space	4		| remote writes the card never finished
at_tx_spins:	.space	4		| turns spent waiting for the transmitter
AT_LONGS = 10
next_pkt:	.space	1
tx_busy:	.space	1
tx_page:	.space	1
arp_due:	.space	1
card_up:	.space	1
cpu030:		.space	1
	.even
