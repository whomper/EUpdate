/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * enec.c - an EtherNEC or NetUSBee for Hatari: an RTL8019AS (a DP8390) in
 * 8-bit mode on the cartridge port. A read of $FA0000+reg*512 reads a
 * register; a read of $FB0000+reg*512+val*2 writes val to it (the
 * cartridge port has no write line). Taken from AERA-Atari's
 * common/tests/netbench/model.c, with what a driver under STinG needs
 * besides: the remote DMA wrapping in the receive ring, the transmit taking
 * the wire's time (TXP held, then PTX and TSR), RSR, the overrun bit.
 *
 * On only where HATARI_ENEC=ours,theirs is set: the wire is a UDP socket on
 * 127.0.0.1, one Ethernet frame a datagram, the other end
 * common/net/enec/hatari/wire.py (a TAP interface at 10 Mbit/s). It takes
 * the cartridge's 128 KB, so no GEMDOS hard disk (Hatari's own cartridge
 * code lives there): boot from a floppy.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "main.h"
#include "sysdeps.h"
#include "hatari-glue.h"
#include "maccess.h"
#include "memory.h"
#include "enec.h"

static uint8_t mem[0x10000];
static uint8_t cr = 0x21, isr, pstart = 0x46, pstop = 0x60, bnry = 0x46, tpsr, rcr, tcr, dcr, imr,
	curr = 0x47, par[6], mar[8], tsr, rsr;
static uint16_t tbcr, rsar, rbcr;
static double tx_until;
static int sock = -1;
static struct sockaddr_in them;
static const uint8_t mac[6] = { 0x00, 0x00, 0xe8, 0x12, 0x34, 0x56 };
static unsigned long n_rx, n_tx, n_over;
void enec_report(void);

bool enec_on(void)
{
	return getenv("HATARI_ENEC") != NULL;
}

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec * 1e-9;
}

static void wire(void)
{
	const char *w;
	int a = 47011, b = 47012, i;
	struct sockaddr_in me;
	if (sock >= 0)
		return;
	w = getenv("HATARI_ENEC");
	if (w)
		sscanf(w, "%d,%d", &a, &b);
	sock = socket(AF_INET, SOCK_DGRAM, 0);
	memset(&me, 0, sizeof(me));
	me.sin_family = AF_INET;
	me.sin_port = htons((uint16_t)a);
	me.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (bind(sock, (struct sockaddr *)&me, sizeof(me)) < 0)
		perror("enec: bind");
	i = 1 << 20;
	setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &i, sizeof(i));
	fcntl(sock, F_SETFL, O_NONBLOCK);
	them = me;
	them.sin_port = htons((uint16_t)b);
	for (i = 0; i < 6; i++)
		mem[i * 2] = mem[i * 2 + 1] = mac[i];
	mem[28] = mem[29] = mem[30] = mem[31] = 0x57;
	atexit(enec_report);
	fprintf(stderr, "enec: the card on the cartridge port, its wire udp %d -> %d\n", a, b);
}

static int pages_free(void)
{
	int n = pstop - pstart, used = curr - bnry - 1;
	if (used < 0)
		used += n;
	return n - used - 1;
}

/* the transmit done when the wire has had its time */
static void tx_done(void)
{
	if ((cr & 0x04) && now() >= tx_until) {
		cr &= (uint8_t)~0x04;
		isr |= 0x02;
		tsr = 0x01;
	}
}

/* frames on the wire into the ring: those that don't fit are lost */
static void take(void)
{
	uint8_t f[2000];
	ssize_t n;
	wire();
	if (cr & 1)
		return;
	while ((n = recv(sock, f, sizeof(f), 0)) > 0) {
		int len = (int)n, need, p, next, i;
		uint16_t a;
		uint8_t hdr[4];
		if (len < 60)
			len = 60;
		if (memcmp(f, par, 6) && !(f[0] == 0xff && (rcr & 4))) {
			if (getenv("HATARI_ENEC_DEBUG"))
				fprintf(stderr, "enec: not ours: %02x:%02x:%02x:%02x:%02x:%02x (we %02x:%02x:%02x:%02x:%02x:%02x, rcr %02x)\n",
					f[0], f[1], f[2], f[3], f[4], f[5], par[0], par[1], par[2], par[3], par[4], par[5], rcr);
			continue;
		}
		need = (len + 8 + 255) / 256;	/* the header, the frame, its CRC */
		if (need > pages_free()) {
			isr |= 0x10;
			n_over++;
			continue;
		}
		p = curr;
		next = p + need;
		if (next >= pstop)
			next -= pstop - pstart;
		a = (uint16_t)(p << 8);
		hdr[0] = 0x01;
		hdr[1] = (uint8_t)next;
		hdr[2] = (uint8_t)((len + 4) & 0xff);
		hdr[3] = (uint8_t)((len + 4) >> 8);
		for (i = 0; i < len + 8; i++) {
			mem[a] = i < 4 ? hdr[i] : (i - 4 < n ? f[i - 4] : 0);	/* (the CRC as zeros) */
			a++;
			if (a >= (pstop << 8))
				a = (uint16_t)(pstart << 8);
		}
		curr = (uint8_t)next;
		isr |= 0x01;
		rsr = 0x01;
		n_rx++;
	}
}

static uint8_t dma_rd(void)
{
	uint8_t v = mem[rsar++];
	if (rsar == (pstop << 8) && rsar > 32)
		rsar = (uint16_t)(pstart << 8);
	if (rbcr && !--rbcr)
		isr |= 0x40;
	return v;
}

static void dma_wr(uint8_t v)
{
	if (rsar >= 32)
		mem[rsar] = v;
	rsar++;
	if (rbcr && !--rbcr)
		isr |= 0x40;
}

static uint8_t rd(int reg)
{
	int page = cr >> 6;
	wire();
	if (reg == 0x10)
		return dma_rd();
	if (reg == 0x1f) {
		isr |= 0x80;
		return 0;
	}
	if (reg == 0) {
		tx_done();
		return cr;
	}
	if (page == 0) {
		switch (reg) {
		case 0x03: return bnry;
		case 0x04: tx_done(); return tsr;
		case 0x07: tx_done(); take(); return isr;
		case 0x0a: return 0x50;
		case 0x0b: return 0x70;
		case 0x0c: return rsr;
		}
		return 0;
	}
	if (page == 1) {
		if (reg >= 1 && reg <= 6)
			return par[reg - 1];
		if (reg == 7) {
			take();
			return curr;
		}
		if (reg >= 8)
			return mar[reg - 8];
	}
	return 0;
}

static void wr(int reg, uint8_t v)
{
	int page = cr >> 6;
	wire();
	if (reg == 0x10) {
		dma_wr(v);
		return;
	}
	if (reg == 0x1f) {	/* reset */
		cr = 0x21;
		isr |= 0x80;
		return;
	}
	if (reg == 0) {
		int busy = cr & 0x04;
		cr = (uint8_t)((v & ~0x04) | busy);
		if ((v & 0x04) && (v & 0x02) && !busy) {
			int len = tbcr < 60 ? 60 : tbcr;
			sendto(sock, mem + (tpsr << 8), tbcr, 0, (struct sockaddr *)&them, sizeof(them));
			tx_until = now() + (len + 24) * 8 / 10e6;
			cr |= 0x04;
			n_tx++;
		}
		return;
	}
	if (page == 0) {
		switch (reg) {
		case 0x01: pstart = v; break;
		case 0x02: pstop = v; break;
		case 0x03: bnry = v; break;
		case 0x04: tpsr = v; break;
		case 0x05: tbcr = (uint16_t)((tbcr & 0xff00) | v); break;
		case 0x06: tbcr = (uint16_t)((tbcr & 0xff) | v << 8); break;
		case 0x07: isr &= (uint8_t)~v; break;
		case 0x08: rsar = (uint16_t)((rsar & 0xff00) | v); break;
		case 0x09: rsar = (uint16_t)((rsar & 0xff) | v << 8); break;
		case 0x0a: rbcr = (uint16_t)((rbcr & 0xff00) | v); break;
		case 0x0b: rbcr = (uint16_t)((rbcr & 0xff) | v << 8); break;
		case 0x0c: rcr = v; break;
		case 0x0d: tcr = v; break;
		case 0x0e: dcr = v; break;
		case 0x0f: imr = v; break;
		}
	} else if (page == 1) {
		if (reg >= 1 && reg <= 6)
			par[reg - 1] = v;
		else if (reg == 7)
			curr = v;
		else if (reg >= 8)
			mar[reg - 8] = v;
	}
}

/* one bus cycle: a read in $FA0000-$FAFFFF reads, in $FB0000-$FBFFFF writes */
static uint8_t cycle(uaecptr addr)
{
	uint32_t off = addr & 0x1ffff;
	int reg = (int)(off >> 9) & 0x1f;
	if (off < 0x10000)
		return rd(reg);
	wr(reg, (uint8_t)(off >> 1));
	return 0xff;
}

static uae_u32 REGPARAM3 enec_bget(uaecptr addr)
{
	return cycle(addr);
}

static uae_u32 REGPARAM3 enec_wget(uaecptr addr)
{
	uint8_t v = cycle(addr);
	return (uae_u32)v << 8 | v;
}

static uae_u32 REGPARAM3 enec_lget(uaecptr addr)
{
	uae_u32 hi = enec_wget(addr);
	return hi << 16 | enec_wget(addr + 2);
}

static void REGPARAM3 enec_put(uaecptr addr, uae_u32 v)
{
}

static int REGPARAM3 enec_check(uaecptr addr, uae_u32 size)
{
	return 0;
}

static uint8_t dummy[8];
static uae_u8 * REGPARAM3 enec_xlate(uaecptr addr)
{
	return dummy;
}

addrbank enec_bank = {
	enec_lget, enec_wget, enec_bget,
	enec_put, enec_put, enec_put,
	enec_xlate, enec_check, NULL, "enec", "EtherNEC (RTL8019AS)",
	enec_lget, enec_wget, ABFLAG_IO
};

void enec_report(void)
{
	if (sock >= 0)
		fprintf(stderr, "enec: %lu frames sent, %lu taken in, %lu lost to a full ring\n", n_tx, n_rx, n_over);
}
