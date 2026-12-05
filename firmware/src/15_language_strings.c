#include <stdint.h>
#include "inc/firmware_language.h"

typedef struct { uint32_t address; const char *text; } EnglishText;

/* English UI replacement strings, keyed by the original flash address that
 * disp_string() receives.  Every complete line is at most 16 LCD columns;
 * labels sharing a line with a numeric value stay within columns 0..10. */
static const EnglishText english_texts[] = {
  {0x0754,"FAULT ST"},{0x0760,"CALIB. ERROR"},{0x076c,"CAL MODE"},{0x0778,"V OUT 50%  "},
  {0x0784,"PARAM:"},{0x0790,"  STATUS: STOP  "},{0x4370,"INPUT:        % "},{0x4384,"V OUT:        V "},
  {0x4398,"I OUT:        A "},{0x43ac,"    MODE:       "},{0x47dc,"FAULT "},{0x47e8,"STOP  "},
  {0x47f0,"RUN   "},{0x47fc,"CV  "},{0x4804,"CC  "},{0x480c,"OPEN"},
  {0x4814,"1.BASIC SET     "},{0x4824,"2.PROTECT SET   "},{0x4834,"3.COMM SET      "},{0x4844,"4.FACT RESET    "},
  {0x4854,"1.IU:          c"},{0x4868,"2.IV:          c"},{0x487c,"3.IW:          c"},{0x4890,"4.IOUT:        c"},
  {0x4d58,"1.RUN TIME:     "},{0x4d6c,"   60000H 30M   "},{0x4d80,"2.TOTAL TIME:   "},{0x4d9c,"  PWD: ------   "},
  {0x4dac,"60 S"},{0x4db4,"  INIT SET      "},{0x4dc8,"  PWD: ------   "},{0x522c,"RESET "},
  {0x523c,"RSTART"},{0x56dc,"PWD ERR "},{0x5b18,"5.VOUT:        c"},{0x5b2c,"6.E-STOP:       "},
  {0x5b38,"     "},{0x5b40,"7.RESET:        "},{0x5b54,"8.FDBK:         "},{0x5b68,"9.INPUT:        "},
  {0x5b7c,"10.CTRL:        "},{0x5b90,"11.AMAX LIM     "},{0x5ba4,"                "},{0x6018," ESTP"},
  {0x6020," MODE"},{0x6028," FREE"},{0x6030,"RESET"},{0x6038,"  OFF"},
  {0x6040,"  CHK"},{0x6048,"    V"},{0x6050,"    I"},{0x6058,"   FC"},
  {0x6060,"   HC"},{0x6474,"     "},{0x647c,"     "},{0x6488,"1.BASIC SET     "},
  {0x649c,"2.PROTECT SET   "},{0x64b0,"3.COMM SET      "},{0x64c4,"4.FACT RESET    "},{0x64d8,"5.PID SET       "},
  {0x64ec,"6.SYNC CAL      "},{0x6500,"7.RUN TIME      "},{0x6514,"8.VERSION       "},{0x6528,"9.CUR BAL       "},
  {0x6540,"1.MODE:         "},{0x6554,"2.V RANGE:     V"},{0x6568,"3.I RANGE:     A"},{0x657c,"4.CT RATIO:    A"},
  {0x6594,"   CV"},{0x659c,"   CC"},{0x65a4,"   OL"},{0x65bc,"1.OVP:         V"},
  {0x65d0,"2.OV TIME:     S"},{0x65e4,"3.UVP:         V"},{0x65f8,"4.UV TIME:     S"},{0x6a18,"1.ADDR:         "},
  {0x6a2c,"2.BAUD:         "},{0x6a40,"3.PARITY:       "},{0x6a54,"4.COMM CHK:     "},{0x6a78,"EVEN  "},
  {0x6a80,"ODD   "},{0x6a88,"NONE  "},{0x6a94,"   ON"},{0x6aa4,"1.PID MODE:     "},
  {0x6ab8,"2.KP:           "},{0x6acc,"3.KI:           "},{0x6ae0,"4.KD:      AUTO "},{0x6af8," FAST"},
  {0x6b08,"  MED"},{0x6b14," SLOW"},{0x6b24," CUST"},{0x6b34,"SYNC CAL"},
  {0x6b40,"V OUT 50%  "},{0x6b4c,"PARAM:"},{0x6b58,"  STATUS:  STOP "},{0x6b78,"MODEL:PC6M-10   "},
  {0x6b84,"VER:V2.0        "},{0x6b94,"MFR:XIANPOWER   "},{0x6ba4,"TEL:02984205750 "},{0x6bb8,"CURR BALANCE"},
  {0x6fe4,"5.V LIM:       V"},{0x6ff8,"6.I LIM:       A"},{0x700c,"7.SOFT ST:     S"},{0x7020,"8.SOFT SP:     S"},
  {0x7034,"9.AMIN LIM      "},{0x7048,"10.PH SFT:      "},{0x705c,"11.CTRL:        "},{0x7068,"     "},
  {0x7070,"12.START:       "},{0x7084,"13.E-STOP:      "},{0x7098,"14.FDBK:        "},{0x70ac,"15.INPUT:       "},
  {0x70c0,"16.AMAX LIM     "},{0x7974,"V"},{0x7980,"A"},{0x7998,"  REM"},
  {0x79a0,"  LOC"},{0x79a8,"  PAN"},{0x79b4,"  JOG"},{0x79bc," HOLD"},
  {0x7e10,"IF OVLD:       A"},{0x7e24,"IF OVLD T:     S"},{0x7e38,"CT OVLD:       A"},{0x7e4c,"CT OVLD T:     S"},
  {0x7e60,"9.PH LOSS:      "},{0x7e6c,"     "},{0x7e74,"10.3PH BAL:    %"},{0x86e0,"%"},
  {0x8b2c,"1 STOP"},{0x8f44,"      "},{0x8f6c,"   RESTORING    "},{0x8f78,"   COMPLETE     "},
  {0x8f88,"   RESTART      "},{0x8f9c,"   FACT RESET   "},{0x9400,"5.START PT:     "},{0x9414,"6.END PT:       "},
  {0x9428,"7.FAST STP:     "},{0x943c,"8.MED STEP:     "},{0x9450,"9.SLOW STP:     "},{0xa130,"9.CUR BAL       "},
  {0xa140,"               "},{0xa158,"FAULT ST"},{0xa164,"     NONE       "},{0xa178,"    PH LOSS     "},
  {0xa578,"    IF OVLD     "},{0xa590,"    OVP TRIP    "},{0xa5a4,"    UVP TRIP    "},{0xa5b8,"    CT OVLD     "},
  {0xa5cc,"    PH SEQ ERR  "},{0xa5e0,"    3PH IMBAL   "},{0xa5f4,"    IF OC TRIP  "},{0xa608,"    CT OC TRIP  "},
  {0xa61c,"    FB FAIL     "},{0xa630,"    BAT REV     "},{0xa644,"     OT TRIP    "},{0xa658,"    COMM ERR    "},
  {0xa66c,"    FREQ ERR    "},{0xac1c,"STOP "},{0xffff0001,"9.LANGUAGE      "},{0xffff0002,"SELECT LANGUAGE"},
  {0xffff0003,"1.CHINESE"},{0xffff0004,"2.ENGLISH"}
};

uint32_t ui_language_translate(uint32_t canonical_address, uint32_t chinese_address)
{
  uint32_t i;
  if (ui_language_get() != UI_LANGUAGE_ENGLISH) return chinese_address;
  for (i = 0; i < sizeof(english_texts) / sizeof(english_texts[0]); ++i)
    if (english_texts[i].address == canonical_address) return (uint32_t)english_texts[i].text;
  return chinese_address;
}
