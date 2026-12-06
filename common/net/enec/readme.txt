AERANEC.STX: a faster STinG driver for the EtherNEC and the NetUSBee
=====================================================================

What it is: a STinG port driver for the RTL8019AS on the cartridge port
(an EtherNEC, or a NetUSBee's network side), written in 68000 assembly,
for every ST, STE, TT and Falcon. It replaces ENEC.STX and behaves the
same to STinG: the same port, "EtherNet", the same settings in STinG's
Ports dialog, the same ARP. What it does faster:
  - it sends everything STinG has queued at each poll (ENEC.STX sends one
    datagram a poll), while the poll has had less than 10 ms;
  - it empties the card's whole receive ring at each poll, reading four
    bytes an instruction straight into STinG's datagrams;
  - small frames (acknowledgements, ARP) have a transmit buffer of their
    own on the card, so they are written while a big frame goes out;
  - on a 68030 the data cache is off only while the card is touched.

Install
  1. In the STING folder (usually C:\STING), rename ENEC.STX to ENEC.STY.
     STinG loads only files ending .STX, so it stays there, unused.
  2. Copy aeranec.stx into the STING folder.
  3. Reboot. The port is still called EtherNet: its address, mask and
     other settings in STinG's CPX stay as they were.
  Keep your MSS (1460), receive window (5840) and Delay as they are.

Going back
  Delete AERANEC.STX (or rename it AERANEC.STY), rename ENEC.STY back to
  ENEC.STX, and reboot.

If it doesn't work
  If STinG says at boot that no EtherNEC or NetUSBee answers, the card
  wasn't found on the cartridge port. Send back what the screen says at
  boot, and whether ENEC.STX works on the same machine.

Licence: GPL-2.0-or-later. Copyright (C) 2026 AERA | Erez Yaary.
