#include <malloc.h>
#include <unistd.h>
#include <stdint.h>
#include <stdbool.h>

#define PSMCT32  0x00
#define PSMCT24  0x01
#define PSMCT16  0x02
#define PSMCT16S 0x10

static uint64_t convertLEtoBE64(uint64_t value) {
  union {
    struct {
      uint8_t  sevByte: 8;
      uint8_t  sixByte: 8;
      uint8_t  eigByte: 8;
      uint8_t  fivByte: 8;
      uint8_t  fouByte: 8;
      uint8_t  thiByte: 8;
      uint8_t  secByte: 8;
      uint8_t  firByte: 8;
    } bytes;
    uint64_t value;
  } temporary;

  temporary.bytes.firByte = value;
  temporary.bytes.secByte = value >> 8;
  temporary.bytes.thiByte = value >> 16;
  temporary.bytes.fouByte = value >> 24;
  temporary.bytes.fivByte = value >> 32;
  temporary.bytes.sixByte = value >> 40;
  temporary.bytes.sevByte = value >> 48;
  temporary.bytes.eigByte = value >> 56;
  return temporary.value;
};

typedef struct GSmain {
  /* Coloque registradores aqui */
  volatile uint64_t*  pMode;  
  volatile uint64_t*  BgColor;
  volatile uint64_t*  Display1;
  volatile uint64_t*  DispFB1;
  volatile uint64_t*  Display2;
  volatile uint64_t*  DispFB2;
  volatile uint64_t*  sMode2;
} GSmain;

typedef union {
  struct { 
    int  FBP: 9; /* Endereço pra GS usar de framebuffer */
    int  FBW: 6; /* Largura da tela dividida por 64 (Width / 64) */

    /* FOCO: Use caso queira alterar o tipo de pixel que é altamente
    desejável dependendo do projeto */
    char  PSM: 5;
    int  FILL: 12; /* WARNING: Não mexa, mantido apenas pra ocupar espaço */

    int  DBX: 11; /* Posição do FrameBuffer X */
    int  DBY: 11; /* Posição do FrameBuffer Y */
  } options;
  uint64_t  value;
} unionFrameBuffer;
  
typedef union {
  struct {
    bool      en1: 1;
    bool      en2: 1;
    char      crtMD: 3;
    bool      mMod: 1;
    bool      aMod: 1;
    bool      sLBG: 1;
    uint8_t   ALP: 8;
  } options;
  uint64_t value;
} unionPMode;

typedef union {
  struct {
    uint64_t  DX: 12;
    uint64_t  DY: 11;

  /* OPCIONAL: Use caso queira manipular a escala da tela */
    uint64_t  MAGH: 4;
    uint64_t  MAGV: 2;

    uint64_t  FILL: 3; /* Mantido apenas pra ocupar espaço limpo */
    uint64_t  DW: 12;
    uint64_t  DH: 11;
  } options;
  uint64_t value;
} unionDisplay;

typedef union {
  struct {
    unsigned int  INT: 1;
    unsigned int  FFMD: 1;
    int  DPMS: 2;
  } options;
  uint64_t  value;
} unionSMODE;

typedef struct {
  uint64_t  screenWidth1;
  uint64_t  screenHeight1;
  uint64_t  screenPosX1;
  uint64_t  screenPosY1;

  /* OPCIONAL: Somente use caso você quiser usar
  o segunda tela / framebuffer 2 */
  uint64_t  screenWidth2;
  uint64_t  screenHeight2;
  uint64_t  screenPosX2;
  uint64_t  screenPosY2;

  /* a GS pode usar dois displays, são ativadas a partir da enDisplay1 e da enDisplay2
  Opções de Alpha Blending ou alpha são consideradas com outros registradores abaixo
  Onde voce pode usar o alpha do primeiro ou do segundo Display */
  bool      enDisplay1 /* Ativar o Primeiro Display */;
  bool      enDisplay2; /* Ativar o Segundo Display */
  char      crtMOD; /* Não sei direto explicar essa, mas não aconselho mexer, é tipo um Enable pro CRT */
  bool      mMod; /* 0 -> Valor do Primeiro Display será usado; 1 -> Valor do registrador ALP será usado */
  bool      aMod; /* 0 -> Valor do Primeiro Display será usado; 1 -> Valor do Segundo Display será usado */
  uint8_t   disAlpha; /* Valor setado pra ALPHA geral do Display */
  uint32_t  color; /* Cor usada no fundo da tela */
  char      PSM; /* PSM utilizado na inicialização */
  uint64_t  MAGH; /* Magnitude Horizontal utilizado na inicialização */
  uint64_t  MAGV; /* Magnitude Vertical utilizado na inicialização */
  bool      sLBG;
  bool      Interlaced;

  unionPMode    pMode;
  unionDisplay  Display1;
  unionDisplay  Display2;
  unionFrameBuffer  DispFB1;
  unionFrameBuffer  DispFB2;
  unionSMODE        sMode2;

} DisplayOptions;

static void initializeGS(GSmain* gs, DisplayOptions* options) {

  if (options->enDisplay1) {
    options->pMode.options.en1 = 1;
  }
  if (options->enDisplay2) {
    options->pMode.options.en2 = 1;
  }
  if (options->aMod) {
    options->pMode.options.aMod = 1;
  }
  if (options->crtMOD) {
    options->pMode.options.crtMD = 1;
  }
  if (options->sLBG) {
    options->pMode.options.sLBG = 1;
  }
  if (options->Interlaced) {
    options->sMode2.options.INT = 1;
  }
  
  options->pMode.options.ALP = options->disAlpha;

  options->Display1.options.DX = options->screenPosX1;
  options->Display1.options.DY = options->screenPosY1;
  options->Display1.options.DW = options->screenWidth1 * (options->MAGH + 1);
  options->Display1.options.DH = options->screenHeight1;

  if (options->Display1.options.MAGH == 0 || options->Display1.options.MAGV == 0) {
    options->Display1.options.MAGH = 1; 
    options->Display1.options.MAGV = 1;
  } else {
    options->Display1.options.MAGH = options->MAGH;
    options->Display1.options.MAGV = options->MAGV;
  }

  /* WARNING: Isso apenas seta os valores do segundo display
  mas somente será usado caso a opção enDisplay1 esteja ativa */
  if (options->enDisplay2) {
    options->Display2.options.DW = options->screenWidth2;
    options->Display2.options.DH = options->screenHeight2;
    options->Display2.options.MAGH = 1; 
    options->Display2.options.MAGV = 1;
  }

  options->DispFB1.options.FBP = (0x1F / 2048);
  options->DispFB1.options.FBW = (options->Display1.options.DW /  64); 
  options->DispFB1.options.PSM = (options->PSM);
  options->DispFB1.options.DBX = (options->Display1.options.DX);
  options->DispFB1.options.DBY = (options->Display1.options.DY);

  if (options->enDisplay2) {
    *gs->Display2 = options->Display2.value;
    *gs->DispFB2 = options->DispFB2.value;
  }
  *gs->pMode = options->pMode.value;
  *gs->Display1 = options->Display1.value;
  *gs->DispFB1 = options->DispFB1.value;
  *gs->BgColor = options->color;
  *gs->sMode2 = options->sMode2.value;
};

/* Essa função apenas seta registradores basicos, ela é importante
mas pode ser feito apenas uma atribuição ao invés de uma função */
static void callGS(GSmain* gs, DisplayOptions* options) {
  gs->pMode = (uint64_t*)    0x12000000;
  gs->BgColor = (uint64_t*)  0x120000E0;
  gs->DispFB1 = (uint64_t*)  0x12000070;
  gs->Display1 = (uint64_t*) 0x12000080;
  gs->DispFB2 = (uint64_t*)  0x12000090;
  gs->Display2 = (uint64_t*) 0x120000A0;
  gs->sMode2 = (uint64_t*)   0x12000020;

  *gs->pMode = 0;
  *gs->Display1 = 0;
  *gs->DispFB1 = 0;
  *gs->Display2 = 0;
  *gs->DispFB2 = 0;
  *gs->BgColor = 0;
  *gs->sMode2 = 0;

  options->pMode.options.crtMD = 0x1;
  options->screenPosX1 = 0;
  options->screenPosY1 = 0;
  options->screenPosX2 = 0;
  options->screenPosY2 = 0;
  options->MAGH = 3;
  options->MAGV = 1;
  options->PSM = PSMCT32;
  options->screenWidth1 = 0;
  options->screenHeight1 = 0;
  options->screenWidth2 = 0;
  options->screenHeight2 = 0;
}

GSmain gsMain;
DisplayOptions gsOptions;

int main() {
  callGS(&gsMain, &gsOptions);

  /* Ativando a primeira tela com a devida resolução */
  gsOptions.enDisplay1 = 1;
  gsOptions.screenWidth1 = 640;
  gsOptions.screenHeight1 = 480;
  gsOptions.Interlaced = false;

  /* Opções Extras */
  gsOptions.enDisplay2 = 0;
  gsOptions.mMod = 1;
  gsOptions.aMod = 1;
  gsOptions.sLBG = 1;
  gsOptions.PSM = PSMCT32;
  gsOptions.disAlpha = 0xFF;
  gsOptions.color = 0xFFFFFF;

  uint32_t colors[5] = {
    0xFF0000,
    0xFFFF00,
    0xFF00FF,
    0xFF0000,
    0xFFFFFF,
  };
  
  initializeGS(&gsMain, &gsOptions);
  int i;
  
  while (1) {
    *gsMain.BgColor = colors[i++];
    sleep(1);
    if (i > 5) {
      i = 0;
    }
  };
  return 0;
}
