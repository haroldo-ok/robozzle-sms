CC=sdcc
AS=sdasz80
IHX2SMS=ihx2sms
DEVKITSMS_BASE=../devkitSMS
SMSLIB_BASE=$(DEVKITSMS_BASE)/SMSlib
SMSLIB_INCDIR=$(SMSLIB_BASE)/src
PEEP_RULES=$(SMSLIB_BASE)/src/peep-rules.txt
CRT0=$(DEVKITSMS_BASE)/crt0/crt0_sms.rel
SMSLIB_LIB=$(SMSLIB_BASE)/SMSlib.lib

SRCDIR=src
CFLAGS=-mz80 --opt-code-size -I$(SMSLIB_INCDIR) -I$(SRCDIR) --peep-file $(PEEP_RULES)
LDFLAGS=-mz80 --no-std-crt0 --data-loc 0xC000 --code-loc 0x0220

PROGNAME=robozzle

OBJS=$(SRCDIR)/main.rel $(SRCDIR)/engine.rel $(SRCDIR)/tiles.rel $(SRCDIR)/ui.rel $(SRCDIR)/puzzle_bank.rel

# must come before any rule that references BANK_OBJS/BANK_LDFLAGS in its
# prerequisite list, since prerequisites are expanded at parse time
include banks.mk

.DEFAULT_GOAL := all

all: $(PROGNAME).sms

%.rel: %.c $(SRCDIR)/robozzle.h $(SRCDIR)/puzzle_bank_meta.h
	$(CC) $(CFLAGS) -c $< -o $@

$(PROGNAME).ihx: $(OBJS) $(BANK_OBJS)
	$(CC) -o $@ $(LDFLAGS) $(BANK_LDFLAGS) $(CRT0) $(SMSLIB_LIB) $(OBJS) $(BANK_OBJS)

$(PROGNAME).sms: $(PROGNAME).ihx
	makesms -pp $(PROGNAME).ihx $@

clean:
	rm -f $(SRCDIR)/*.rel $(SRCDIR)/*.asm $(SRCDIR)/*.sym $(SRCDIR)/*.lst $(SRCDIR)/*.noi *.ihx *.lk *.map *.sms *.noi banks/*.rel banks/*.lst banks/*.sym

.PHONY: $(PROGNAME).ihx clean all
