#pragma once
#include <stddef.h>
#include <stdint.h>
/* DATA catalog 4FAC, file 0x4FAC0, pack 1 */
#pragma pack(push, 1)
struct DataSeg {
    uint8_t unknown_0000[2]; /* w 0 2 */
    uint16_t OM_ObjNr; /* w 2 2 */
    uint8_t D1_Loop; /* w 4 1 */ /* w 4 2 */
    uint8_t unknown_0005[1];
    uint8_t D1_TextY[12]; /* w 6 1 */ /* w 6 2 */ /* w 8 1 */ /* w 8 2 */ /* w a 2 */ /* w c 4 */ /* w 10 2 */
    uint8_t D1_MixFrq[2]; /* w 12 2 */
    uint16_t w_0014; /* w 14 2 */
    uint8_t unknown_0016[16]; /* w 16 2 */ /* w 18 2 */ /* w 1a 1 */ /* w 1a 2 */
    uint16_t MOVIE_FrameProc; /* w 26 2 */
    uint16_t w_0028; /* w 28 2 */
    uint16_t DS_nSeq; /* w 2a 2 */
    uint16_t DS_nObjects; /* w 2c 2 */
    uint16_t w_002e; /* w 2e 2 */
    uint16_t w_0030; /* w 30 2 */
    uint16_t w_0032; /* w 32 2 */
    uint8_t VRA_MaxUseList[16];
    uint8_t VRAC_LodPos[246];
    uint8_t ButtonText[770];
    uint8_t ShortCut[70];
    uint8_t FTOkBox[220];
    uint8_t OkBoxdesk[30];
    uint8_t WinSprNames[26];
    uint16_t VRM_CurrentWS; /* w 596 2 */
    uint8_t ItemActionNames[442];
    uint16_t w_0752; /* w 752 2 */
    uint16_t w_0754; /* w 754 2 */
    uint16_t w_0756; /* w 756 2 */
    uint16_t w_0758; /* w 758 2 */
    uint8_t unknown_075a[30];
    uint16_t w_0778; /* w 778 2 */
    uint16_t w_077a; /* w 77a 2 */
    uint16_t w_077c; /* w 77c 2 */
    uint16_t w_077e; /* w 77e 2 */
    uint16_t w_0780; /* w 780 2 */
    uint8_t b_0782; /* w 782 1 */
    uint8_t unknown_0783[51];
    uint8_t VRNET_KeyboardEnable; /* w 7b6 1 */
    uint8_t unknown_07b7[13];
    uint8_t VRdesk[150];
    uint8_t VRM_ItemList[2];
    uint16_t w_085c; /* w 85c 2 */
    uint16_t w_085e; /* w 85e 2 */
    uint8_t unknown_0860[2];
    uint16_t w_0862; /* w 862 2 */
    uint16_t w_0864; /* w 864 2 */
    uint8_t unknown_0866[2];
    uint16_t w_0868; /* w 868 2 */
    uint16_t w_086a; /* w 86a 2 */
    uint8_t unknown_086c[432];
    uint8_t VRM_ActionList[8]; /* w a1e 2 */
    uint16_t w_0a24; /* w a24 2 */
    uint16_t w_0a26; /* w a26 2 */
    uint8_t unknown_0a28[2];
    uint16_t w_0a2a; /* w a2a 2 */
    uint16_t w_0a2c; /* w a2c 2 */
    uint8_t unknown_0a2e[432];
    uint8_t SaveGameNames[192];
    uint8_t OldSaveStr[32];
    uint16_t CurSaveGame; /* w cbe 2 */
    uint8_t SaveIt; /* w cc0 1 */
    uint8_t unknown_0cc1[1];
    uint8_t FTW_RealTime; /* w cc2 1 */
    uint8_t unknown_0cc3[1];
    uint8_t RC[4];
    uint8_t ConvHexTable[16];
    uint8_t ConvHexTable2[16];
    uint8_t ConvHexTable3[16];
    uint16_t FTW_SprButtons; /* w cf8 2 */
    uint8_t FTC_BG[2];
    uint8_t FTW_Colors[30];
    uint16_t FTC_S1; /* w d1a 2 */
    uint16_t FTC_S1Text; /* w d1c 2 */
    uint16_t FTC_S2; /* w d1e 2 */
    uint8_t FTC_S2Text[2];
    uint16_t FTC_S1D; /* w d22 2 */
    uint16_t FTC_S1L; /* w d24 2 */
    uint16_t FTC_S2D; /* w d26 2 */
    uint16_t FTC_S2L; /* w d28 2 */
    uint16_t FTWFnt; /* w d2a 2 */
    uint16_t w_0d2c; /* w d2c 2 */
    uint16_t w_0d2e; /* w d2e 2 */
    uint8_t unknown_0d30[2];
    uint8_t FTC[10];
    uint16_t VRW_nSprites; /* w d3c 2 */
    uint16_t VRW_SpriteDefPtr; /* w d3e 2 */
    uint16_t w_0d40; /* w d40 2 */
    uint16_t VRW_ShadeVal; /* w d42 1 */ /* w d42 2 */
    uint8_t unknown_0d44[46];
    uint16_t w_0d72; /* w d72 2 */
    uint16_t w_0d74; /* w d74 2 */
    uint16_t MouseType; /* w d76 2 */
    uint16_t MouseMode; /* w d78 2 */
    uint16_t MouseAnimType; /* w d7a 2 */
    uint8_t MouseShow; /* w d7c 1 */
    uint8_t unknown_0d7d[5]; /* w d80 2 */
    uint16_t w_0d82; /* w d82 2 */
    uint16_t w_0d84; /* w d84 2 */
    uint8_t unknown_0d86[110]; /* w d86 1 */ /* w d88 2 */ /* w d88 4 */ /* w d8a 2 */
    uint16_t w_0df4; /* w df4 2 */
    uint16_t w_0df6; /* w df6 2 */
    uint16_t VRLF_SpriteNr; /* w df8 2 */
    uint8_t unknown_0dfa[96];
    uint16_t w_0e5a; /* w e5a 2 */
    uint8_t VRC_Enable; /* w e5c 1 */
    uint8_t unknown_0e5d[1];
    uint8_t SHDW_Enable; /* w e5e 1 */
    uint8_t unknown_0e5f[1];
    uint16_t AntProcedureTextures; /* w e60 2 */
    uint8_t PF_srng[4];
    uint16_t PF_cnt1; /* w e66 2 */
    uint16_t PF_cnt2; /* w e68 2 */
    uint16_t PF_cnt3; /* w e6a 2 */
    uint16_t PF_cnt4; /* w e6c 2 */
    uint16_t PF_lcnt1; /* w e6e 2 */
    uint16_t PF_lcnt2; /* w e70 2 */
    uint16_t PF_spd1; /* w e72 2 */
    uint16_t PF_spd2; /* w e74 2 */
    uint16_t PF_spd3; /* w e76 2 */
    uint16_t PF_spd4; /* w e78 2 */
    uint8_t HDF_srng[4];
    uint16_t HDF_cnt1; /* w e7e 2 */
    uint16_t HDF_cnt2; /* w e80 2 */
    uint16_t HDF_cnt3; /* w e82 2 */
    uint16_t HDF_cnt4; /* w e84 2 */
    uint16_t HDF_spd1; /* w e86 2 */
    uint16_t HDF_spd2; /* w e88 2 */
    uint16_t HDF_spd3; /* w e8a 2 */
    uint16_t HDF_spd4; /* w e8c 2 */
    uint8_t CSF_srng[4];
    uint16_t CSF_cnt1; /* w e92 2 */
    uint16_t CSF_cnt2; /* w e94 2 */
    uint16_t CSF_cnt3; /* w e96 2 */
    uint16_t CSF_cnt4; /* w e98 2 */
    uint16_t CSF_spd1; /* w e9a 2 */
    uint16_t CSF_spd2; /* w e9c 2 */
    uint16_t CSF_spd3; /* w e9e 2 */
    uint16_t CSF_spd4; /* w ea0 2 */
    uint8_t PLF_srng[4];
    uint16_t PLF_Cnt1; /* w ea6 2 */
    uint16_t PLF_Cnt2; /* w ea8 2 */
    uint16_t PLF_Cnt3; /* w eaa 2 */
    uint16_t PLF_Cnt4; /* w eac 2 */
    uint16_t PLF_lcnt1; /* w eae 2 */
    uint16_t PLF_lcnt2; /* w eb0 2 */
    uint16_t PLF_spd1; /* w eb2 2 */
    uint16_t PLF_spd2; /* w eb4 2 */
    uint16_t PLF_spd3; /* w eb6 2 */
    uint16_t PLF_spd4; /* w eb8 2 */
    uint8_t PB_srng[4];
    uint16_t PB_cnt1; /* w ebe 2 */
    uint16_t PB_cnt2; /* w ec0 2 */
    uint16_t PB_cnt3; /* w ec2 2 */
    uint16_t PB_cnt4; /* w ec4 2 */
    uint16_t PB_lcnt1; /* w ec6 2 */
    uint16_t PB_lcnt2; /* w ec8 2 */
    uint16_t PB_spd1; /* w eca 2 */
    uint16_t PB_spd2; /* w ecc 2 */
    uint16_t PB_spd3; /* w ece 2 */
    uint16_t PB_spd4; /* w ed0 2 */
    uint16_t CPUTime_UpdateArea; /* w ed2 2 */
    uint16_t w_0ed4; /* w ed4 2 */
    uint8_t Quit; /* w ed6 1 */
    uint8_t unknown_0ed7[1];
    uint16_t w_0ed8; /* w ed8 2 */
    uint8_t b_0eda; /* w eda 1 */
    uint8_t unknown_0edb[1];
    uint16_t TSA_RelDirY; /* w edc 2 */
    uint16_t TSA_RelDirX; /* w ede 2 */
    uint16_t w_0ee0; /* w ee0 2 */
    uint16_t w_0ee2; /* w ee2 2 */
    uint16_t w_0ee4; /* w ee4 2 */
    uint8_t LevelName[14];
    uint8_t WalkKeys4[8];
    uint8_t WalkKeys8[16];
    uint8_t OtherKeys[6];
    uint8_t MovieStart[12];
    uint8_t MovieDest[12];
    uint8_t MovieBreak; /* w f2a 1 */
    uint8_t unknown_0f2b[1];
    uint16_t MovieBreakTime; /* w f2c 2 */
    uint16_t w_0f2e; /* w f2e 2 */
    uint8_t Movie; /* w f30 1 */
    uint8_t FillVMM; /* w f31 1 */
    uint8_t FightMode; /* w f32 1 */
    uint8_t unknown_0f33[1];
    uint16_t Modulo; /* w f34 2 */ /* w f34 4 */
    uint16_t w_0f36; /* w f36 2 */
    uint16_t RBlockViewTabOfs; /* w f38 2 */
    uint16_t w_0f3a; /* w f3a 2 */
    uint8_t MainShipMode; /* w f3c 1 */
    uint8_t RaytraceMode; /* w f3d 1 */
    uint16_t GraphMode; /* w f3e 1 */ /* w f3e 2 */
    uint16_t ShowMenu; /* w f40 2 */
    uint8_t XsizeTab[16];
    uint8_t YsizeTab[16];
    uint8_t XPosMul[16];
    uint8_t YPosMul[16];
    uint16_t VRRC; /* w f82 2 */
    uint16_t NewVRRC; /* w f84 2 */
    uint16_t TmpVPZoom; /* w f86 2 */
    uint16_t w_0f88; /* w f88 2 */
    uint16_t ScreenSize; /* w f8a 2 */
    uint16_t w_0f8c; /* w f8c 2 */
    uint16_t LinearScreenSize; /* w f8e 2 */
    uint16_t w_0f90; /* w f90 2 */
    uint16_t ScreenPosY; /* w f92 2 */
    uint16_t w_0f94; /* w f94 2 */
    uint16_t ScreenPosX; /* w f96 2 */
    uint16_t w_0f98; /* w f98 2 */
    uint16_t ScreenPos; /* w f9a 2 */
    uint16_t w_0f9c; /* w f9c 2 */
    uint16_t NewGraphMode; /* w f9e 2 */
    uint16_t NewScreenSize; /* w fa0 2 */
    uint8_t LampTypes[128];
    uint8_t CameraFreeze; /* w 1022 1 */
    uint8_t UseOldMovementManager; /* w 1023 1 */
    uint16_t MoverFrames; /* w 1024 2 */
    uint16_t w_1026; /* w 1026 2 */
    uint16_t MoverFramesLeft; /* w 1028 2 */ /* w 1028 4 */
    uint16_t w_102a; /* w 102a 2 */
    uint16_t Int_MoverFrames; /* w 102c 2 */
    uint16_t w_102e; /* w 102e 2 */
    uint16_t Int_MoverFramesLeft; /* w 1030 2 */
    uint16_t w_1032; /* w 1032 2 */
    uint16_t Int_MoverTicks; /* w 1034 2 */
    uint16_t w_1036; /* w 1036 2 */
    uint16_t PEB_Head; /* w 1038 2 */
    uint16_t PEB_TailM; /* w 103a 2 */
    uint8_t PEB_Tail[16];
    uint8_t FileIDHDC; /* w 104c 1 */
    uint8_t unknown_104d[61];
    uint8_t FileIDHDO; /* w 108a 1 */
    uint8_t unknown_108b[61];
    uint8_t FileIDHDG; /* w 10c8 1 */
    uint8_t unknown_10c9[61];
    uint8_t PageOfs[4];
    uint16_t PageSeg; /* w 110a 2 */
    uint16_t w_110c; /* w 110c 2 */
    uint16_t PageNr; /* w 110e 2 */
    uint8_t npics[2];
    uint16_t ntxt; /* w 1112 2 */
    uint16_t nmaps; /* w 1114 2 */
    uint16_t ntiltmaps; /* w 1116 2 */
    uint16_t nrendermaps; /* w 1118 2 */
    uint16_t nlamps; /* w 111a 2 */
    uint16_t nspr; /* w 111c 2 */
    uint16_t nEWalls; /* w 111e 2 */
    uint16_t nPrg; /* w 1120 2 */
    uint16_t nobjtype; /* w 1122 2 */
    uint16_t nvecmaps; /* w 1124 2 */
    uint16_t nvecinfo; /* w 1126 2 */
    uint16_t ntinys; /* w 1128 2 */
    uint16_t ncylmaps; /* w 112a 2 */
    uint8_t ProjectCode; /* w 112c 1 */
    uint8_t unknown_112d[3];
    uint16_t ScreenYMin; /* w 1130 2 */
    uint16_t ScreenYMax; /* w 1132 2 */
    uint16_t Supervisor; /* w 1134 2 */
    uint16_t Gamemask; /* w 1136 2 */
    uint8_t GameMusic; /* w 1138 1 */
    uint8_t unknown_1139[1];
    uint16_t KeyMove; /* w 113a 2 */
    uint8_t TweakBitar[4];
    uint8_t HDLevelVer[2];
    uint16_t PlayerNr; /* w 1142 2 */
    uint16_t PlayerObjOfs; /* w 1144 2 */
    uint8_t Player[40];
    uint16_t w_116e; /* w 116e 2 */
    uint16_t w_1170; /* w 1170 2 */
    uint8_t unknown_1172[46];
    uint16_t w_11a0; /* w 11a0 2 */
    uint8_t unknown_11a2[740]; /* w 12b6 2 */
    uint16_t Debug_YTipp; /* w 1486 2 */ /* w 1486 4 */
    uint16_t w_1488; /* w 1488 2 */
    uint16_t VRVEC_TotObjSize; /* w 148a 2 */
    uint16_t w_148c; /* w 148c 2 */
    uint8_t IM_NilVec16[6];
    uint8_t IM_NilVec32[12];
    uint16_t PMVG_NFonts; /* w 14a0 2 */
    uint8_t PMVG_vp[36];
    uint16_t w_14c6; /* w 14c6 2 */
    uint16_t w_14c8; /* w 14c8 2 */
    uint16_t w_14ca; /* w 14ca 2 */
    uint8_t VMM_Init; /* w 14cc 1 */
    uint8_t unknown_14cd[1];
    uint8_t b_14ce; /* w 14ce 1 */
    uint8_t unknown_14cf[59]; /* w 14d1 1 */ /* w 14d2 2 */ /* w 14d6 2 */ /* w 14d8 1 */ /* w 14d8 2 */ /* w 14da 1 */ /* w 14db 1 */ /* w 14dc 1 */ /* w 14dd 1 */ /* w 14de 1 */
    uint16_t w_150a; /* w 150a 2 */
    uint8_t unknown_150c[4];
    uint16_t StdAntChn; /* w 1510 2 */
    uint16_t StdPattLen; /* w 1512 2 */
    uint8_t StdEnvP[576]; /* w 1580 2 */ /* w 1580 4 */ /* w 1582 1 */ /* w 1583 2 */ /* w 1584 1 */ /* w 1586 2 */ /* w 1588 2 */ /* w 158a 2 */ /* w 16ec 2 */
    uint8_t StdVolEnvAnt[12];
    uint8_t StdVolEnvSust[12];
    uint8_t StdVolEnvReps[12];
    uint8_t StdVolEnvRepe[12];
    uint8_t StdPanEnvAnt[12];
    uint8_t StdPanEnvSust[12];
    uint8_t StdPanEnvReps[12];
    uint8_t StdPanEnvRepe[12];
    uint8_t StdFadeOut[12];
    uint8_t StdVibSpeed[12];
    uint8_t StdVibDepth[12];
    uint8_t StdVibSweep[12];
    uint8_t StdVibType[12];
    uint8_t StdVolEnvTyp[12];
    uint8_t StdPanEnvTyp[830];
    uint16_t Tick; /* w 1b3a 2 */ /* w 1b3a 4 */
    uint16_t w_1b3c; /* w 1b3c 2 */
    uint16_t Frames; /* w 1b3e 2 */
    uint16_t KBP1; /* w 1b40 2 */
    uint16_t KBP2; /* w 1b42 2 */
    uint8_t Key224[1];
    uint8_t KeyFlags; /* w 1b45 1 */
    uint16_t KeyLayout; /* w 1b46 2 */
    uint8_t KeyReleased[1];
    uint8_t CSAFlag; /* w 1b49 1 */
    uint8_t LastKeyTimeStamp[4];
    uint16_t MouseMinX; /* w 1b4e 2 */
    uint16_t MouseMaxX; /* w 1b50 2 */
    uint16_t MouseMinY; /* w 1b52 2 */
    uint16_t MouseMaxY; /* w 1b54 2 */
    uint8_t MouseAntButt; /* w 1b56 1 */
    uint8_t MouseButton; /* w 1b57 1 */
    uint16_t MouseX; /* w 1b58 2 */
    uint16_t MouseY; /* w 1b5a 2 */
    uint16_t MouseDX; /* w 1b5c 2 */
    uint16_t MouseDY; /* w 1b5e 2 */
    uint16_t MouseSpeed; /* w 1b60 2 */
    uint8_t MouseRealProc[4]; /* w 1b62 2 */ /* w 1b64 2 */
    uint8_t MouseProtProc[4]; /* w 1b66 2 */ /* w 1b68 2 */
    uint8_t JoystickInitialized; /* w 1b6a 1 */
    uint8_t unknown_1b6b[1];
    uint16_t JoystickDetected; /* w 1b6c 2 */
    uint16_t IOResVar; /* w 1b6e 2 */
    uint16_t AntFiles; /* w 1b70 2 */
    uint16_t MegaFileSize; /* w 1b72 2 */
    uint16_t w_1b74; /* w 1b74 2 */
    uint16_t Transferred; /* w 1b76 1 */ /* w 1b76 2 */
    uint16_t w_1b78; /* w 1b78 2 */
    uint8_t CPUNoLoadValue[4];
    uint16_t Files; /* w 1b7e 2 */
    uint16_t w_1b80; /* w 1b80 2 */
    uint8_t b_1b82; /* w 1b82 1 */
    uint8_t unknown_1b83[1];
    uint16_t w_1b84; /* w 1b84 2 */
    uint8_t unknown_1b86[2];
    uint16_t w_1b88; /* w 1b88 2 */
    uint16_t w_1b8a; /* w 1b8a 2 */
    uint8_t b_1b8c; /* w 1b8c 1 */
    uint8_t unknown_1b8d[5];
    uint16_t w_1b92; /* w 1b92 2 */
    uint16_t w_1b94; /* w 1b94 2 */
    uint8_t unknown_1b96[8];
    uint8_t b_1b9e; /* w 1b9e 1 */
    uint8_t unknown_1b9f[1];
    uint16_t w_1ba0; /* w 1ba0 2 */
    uint16_t w_1ba2; /* w 1ba2 2 */
    uint8_t unknown_1ba4[8];
    uint16_t w_1bac; /* w 1bac 2 */
    uint16_t w_1bae; /* w 1bae 2 */
    uint16_t w_1bb0; /* w 1bb0 2 */
    uint16_t w_1bb2; /* w 1bb2 2 */
    uint16_t w_1bb4; /* w 1bb4 2 */
    uint16_t w_1bb6; /* w 1bb6 2 */
    uint16_t w_1bb8; /* w 1bb8 2 */
    uint16_t w_1bba; /* w 1bba 2 */
    uint16_t w_1bbc; /* w 1bbc 2 */
    uint16_t w_1bbe; /* w 1bbe 2 */
    uint16_t w_1bc0; /* w 1bc0 2 */
    uint16_t w_1bc2; /* w 1bc2 2 */
    uint16_t OSMode; /* w 1bc4 2 */
    uint16_t DSegID; /* w 1bc6 1 */ /* w 1bc6 2 */
    uint16_t CSegID; /* w 1bc8 1 */ /* w 1bc8 2 */
    uint16_t LDTID; /* w 1bca 2 */
    uint8_t HW_IntRecursion[2];
    uint8_t Bitar[8];
    uint8_t TextAttr; /* w 1bd6 1 */
    uint8_t ZeroDivideException; /* w 1bd7 1 */
    uint16_t AntMemBlock; /* w 1bd8 2 */
    uint8_t ExceptionMsg[888];
    uint16_t w_1f52; /* w 1f52 2 */
    uint16_t w_1f54; /* w 1f54 2 */
    uint16_t w_1f56; /* w 1f56 2 */
    uint16_t w_1f58; /* w 1f58 2 */
    uint8_t unknown_1f5a[11]; /* w 1f5a 2 */ /* w 1f5c 2 */
    uint8_t b_1f65; /* w 1f65 1 */
    uint8_t b_1f66; /* w 1f66 1 */
    uint8_t b_1f67; /* w 1f67 1 */
    uint16_t w_1f68; /* w 1f68 2 */
    uint16_t w_1f6a; /* w 1f6a 2 */
    uint8_t unknown_1f6c[454];
    uint8_t OvrCodeList[2];
    uint16_t OvrHeapSize; /* w 2134 2 */
    uint8_t OvrDebugPtr[4];
    uint16_t OvrHeapOrg; /* w 213a 2 */
    uint16_t OvrHeapPtr; /* w 213c 2 */
    uint16_t OvrHeapEnd; /* w 213e 2 */
    uint16_t OvrLoadList; /* w 2140 2 */
    uint8_t OvrDosHandle[2];
    uint8_t OvrEmsHandle[2];
    uint8_t HeapOrg[2];
    uint16_t w_2148; /* w 2148 2 */
    uint8_t HeapPtr[2]; /* w 214a 2 */
    uint16_t w_214c; /* w 214c 2 */
    uint8_t HeapEnd[2]; /* w 214e 2 */
    uint16_t w_2150; /* w 2150 2 */
    uint8_t FreeList[2];
    uint16_t w_2154; /* w 2154 2 */
    uint8_t FreeZero[4];
    uint16_t HeapError; /* w 215a 2 */
    uint16_t w_215c; /* w 215c 2 */
    uint16_t ExitProc; /* w 215e 2 */
    uint16_t w_2160; /* w 2160 2 */
    uint16_t ExitCode; /* w 2162 2 */
    uint16_t ErrorAddr; /* w 2164 2 */
    uint16_t w_2166; /* w 2166 2 */
    uint16_t PrefixSeg; /* w 2168 2 */
    uint8_t StackLimit[2];
    uint16_t InOutRes; /* w 216c 2 */
    uint16_t RandSeed; /* w 216e 2 */
    uint16_t w_2170; /* w 2170 2 */
    uint16_t SelectorInc; /* w 2172 2 */
    uint16_t Seg0040; /* w 2174 2 */
    uint16_t SegA000; /* w 2176 2 */
    uint16_t SegB000; /* w 2178 2 */
    uint16_t SegB800; /* w 217a 2 */
    uint8_t Test8086; /* w 217c 1 */
    uint8_t Test8087[1];
    uint8_t FileMode[16];
    uint8_t CPUTime_Start[4];
    uint16_t CPUTime_Total; /* w 2192 2 */
    uint16_t w_2194; /* w 2194 2 */
    uint16_t CPUTime_Render; /* w 2196 2 */
    uint16_t w_2198; /* w 2198 2 */
    uint8_t CPUTime_WallStart[4];
    uint16_t CPUTime_Wall; /* w 219e 2 */
    uint16_t w_21a0; /* w 21a0 2 */
    uint16_t CPUTime_RoomRotate; /* w 21a2 2 */
    uint16_t w_21a4; /* w 21a4 2 */
    uint16_t CPUTime_Floor; /* w 21a6 2 */
    uint16_t w_21a8; /* w 21a8 2 */
    uint16_t CPUTime_Objects; /* w 21aa 2 */
    uint16_t w_21ac; /* w 21ac 2 */
    uint16_t CPUTime_StatusBar; /* w 21ae 2 */
    uint16_t w_21b0; /* w 21b0 2 */
    uint16_t CPUTime_Lensf; /* w 21b2 2 */
    uint16_t w_21b4; /* w 21b4 2 */
    uint16_t CPUTime_ObjectMove; /* w 21b6 2 */
    uint16_t w_21b8; /* w 21b8 2 */
    uint16_t CPUTime_Supervisor; /* w 21ba 2 */
    uint16_t w_21bc; /* w 21bc 2 */
    uint16_t HTabY; /* w 21be 2 */
    uint16_t GroundMapNr; /* w 21c0 2 */
    uint16_t SSS_Width; /* w 21c2 2 */
    uint16_t SSS_Height; /* w 21c4 2 */
    uint16_t SSS_XSize; /* w 21c6 2 */
    uint16_t SSS_Aspect; /* w 21c8 2 */
    uint8_t SSS_Zoom[2];
    uint16_t RoomCnt; /* w 21cc 2 */
    uint16_t nRR; /* w 21ce 2 */
    uint8_t RR[1026];
    uint8_t RRPass[1026];
    uint16_t D1_Fnt; /* w 29d4 2 */
    uint16_t D1_TickTockTime; /* w 29d6 2 */
    uint16_t w_29d8; /* w 29d8 2 */
    uint16_t i; /* w 29da 2 */
    uint16_t v; /* w 29dc 2 */
    uint16_t w_29de; /* w 29de 2 */
    uint16_t w_29e0; /* w 29e0 2 */
    uint16_t w_29e2; /* w 29e2 2 */
    uint16_t w_29e4; /* w 29e4 2 */
    uint16_t w_29e6; /* w 29e6 2 */
    uint8_t camt[4];
    uint16_t w_29ec; /* w 29ec 2 */
    uint16_t w_29ee; /* w 29ee 2 */
    uint8_t unknown_29f0[4];
    uint16_t camt2; /* w 29f4 2 */
    uint16_t w_29f6; /* w 29f6 2 */
    uint16_t w_29f8; /* w 29f8 2 */
    uint16_t w_29fa; /* w 29fa 2 */
    uint8_t unknown_29fc[4];
    uint16_t acobj; /* w 2a00 2 */
    uint16_t w_2a02; /* w 2a02 2 */
    uint8_t t1[4];
    uint8_t t2[4];
    uint8_t h[4];
    uint8_t DS_ObjCtrl[4];
    uint8_t DS_Seq[8];
    uint32_t d_2a1c; /* w 2a1c 4 */
    uint32_t d_2a20; /* w 2a20 4 */
    uint32_t d_2a24; /* w 2a24 4 */
    uint32_t d_2a28; /* w 2a28 4 */
    uint32_t d_2a2c; /* w 2a2c 4 */
    uint32_t d_2a30; /* w 2a30 4 */
    uint32_t d_2a34; /* w 2a34 4 */
    uint32_t d_2a38; /* w 2a38 4 */
    uint32_t d_2a3c; /* w 2a3c 4 */
    uint32_t d_2a40; /* w 2a40 4 */
    uint32_t d_2a44; /* w 2a44 4 */
    uint32_t d_2a48; /* w 2a48 4 */
    uint32_t d_2a4c; /* w 2a4c 4 */
    uint32_t d_2a50; /* w 2a50 4 */
    uint16_t AIEN_RelAngle; /* w 2a54 2 */
    uint16_t AIEN_Distance; /* w 2a56 2 */
    uint16_t w_2a58; /* w 2a58 2 */
    uint8_t unknown_2a5a[36];
    uint16_t VRAC_nTVAunits; /* w 2a7e 2 */
    uint8_t VRAC_TVAunits[4];
    uint16_t VRAC_nC; /* w 2a84 2 */
    uint8_t VRAC_C[4];
    uint8_t VRAC_ALPtrs[4];
    uint16_t VRA_FirstObj; /* w 2a8e 2 */
    uint8_t VRAC_TVAAIInfo[4];
    uint16_t w_2a94; /* w 2a94 2 */
    uint16_t w_2a96; /* w 2a96 2 */
    uint16_t w_2a98; /* w 2a98 2 */
    uint16_t w_2a9a; /* w 2a9a 2 */
    uint16_t w_2a9c; /* w 2a9c 2 */
    uint16_t w_2a9e; /* w 2a9e 2 */
    uint16_t w_2aa0; /* w 2aa0 2 */
    uint16_t w_2aa2; /* w 2aa2 2 */
    uint16_t w_2aa4; /* w 2aa4 2 */
    uint16_t w_2aa6; /* w 2aa6 2 */
    uint16_t w_2aa8; /* w 2aa8 2 */
    uint16_t w_2aaa; /* w 2aaa 2 */
    uint16_t w_2aac; /* w 2aac 2 */
    uint8_t unknown_2aae[172]; /* w 2aae 2 */ /* w 2ab0 2 */ /* w 2ab2 2 */ /* w 2ab4 2 */ /* w 2ab6 2 */ /* w 2ab8 2 */ /* w 2aba 2 */
    uint16_t VRM_ItemStrArrPtr; /* w 2b5a 2 */
    uint16_t w_2b5c; /* w 2b5c 2 */
    uint16_t VRM_ActionStrArrPtr; /* w 2b5e 2 */
    uint16_t w_2b60; /* w 2b60 2 */
    uint16_t VRM_OldScreen; /* w 2b62 2 */
    uint16_t w_2b64; /* w 2b64 2 */
    uint16_t VRM_HDV; /* w 2b66 2 */
    uint16_t w_2b68; /* w 2b68 2 */
    uint8_t VRM_SBptr[4];
    uint8_t VRM_BookYAdd[2];
    uint16_t w_2b70; /* w 2b70 2 */
    uint16_t VRM_EnemyInfoPic; /* w 2b72 2 */
    uint16_t w_2b74; /* w 2b74 2 */
    uint16_t w_2b76; /* w 2b76 2 */
    uint16_t w_2b78; /* w 2b78 2 */
    uint16_t w_2b7a; /* w 2b7a 2 */
    uint16_t w_2b7c; /* w 2b7c 2 */
    uint16_t w_2b7e; /* w 2b7e 2 */
    uint16_t w_2b80; /* w 2b80 2 */
    uint16_t w_2b82; /* w 2b82 2 */
    uint16_t w_2b84; /* w 2b84 2 */
    uint8_t unknown_2b86[8];
    uint16_t w_2b8e; /* w 2b8e 2 */
    uint16_t w_2b90; /* w 2b90 2 */
    uint16_t w_2b92; /* w 2b92 2 */
    uint8_t unknown_2b94[264]; /* w 2b94 2 */ /* w 2b96 2 */ /* w 2b98 2 */ /* w 2b9a 2 */
    uint8_t FTWCS[2];
    uint16_t Desk; /* w 2c9e 2 */
    uint16_t w_2ca0; /* w 2ca0 2 */
    uint16_t RedrawProc; /* w 2ca2 2 */
    uint16_t w_2ca4; /* w 2ca4 2 */
    uint16_t DelayCnt; /* w 2ca6 2 */
    uint16_t DelayDelay; /* w 2ca8 2 */
    uint16_t VRW_ColorMixTabPtr; /* w 2caa 2 */
    uint16_t w_2cac; /* w 2cac 2 */
    uint16_t w_2cae; /* w 2cae 2 */
    uint16_t w_2cb0; /* w 2cb0 2 */
    uint16_t w_2cb2; /* w 2cb2 2 */
    uint16_t w_2cb4; /* w 2cb4 2 */
    uint16_t w_2cb6; /* w 2cb6 2 */
    uint16_t w_2cb8; /* w 2cb8 2 */
    uint8_t unknown_2cba[42];
    uint16_t VRSPR_Indata; /* w 2ce4 2 */
    uint16_t w_2ce6; /* w 2ce6 2 */
    uint16_t VRSPR_Code32; /* w 2ce8 2 */
    uint16_t w_2cea; /* w 2cea 2 */
    uint16_t w_2cec; /* w 2cec 2 */
    uint16_t VRSPR_DrawObject; /* w 2cee 2 */
    uint16_t w_2cf0; /* w 2cf0 2 */
    uint16_t w_2cf2; /* w 2cf2 2 */
    uint8_t unknown_2cf4[4];
    uint16_t w_2cf8; /* w 2cf8 2 */
    uint16_t w_2cfa; /* w 2cfa 2 */
    uint16_t w_2cfc; /* w 2cfc 2 */
    uint8_t VRC_ValidCams[4];
    uint16_t VRC_nVP; /* w 2d02 2 */
    uint8_t VRC[16];
    uint16_t VRAC_TVA; /* w 2d14 2 */
    uint16_t w_2d16; /* w 2d16 2 */
    uint8_t VRM_VRAObj[108];
    uint16_t w_2d84; /* w 2d84 2 */
    uint8_t unknown_2d86[594];
    uint16_t w_2fd8; /* w 2fd8 2 */
    uint16_t w_2fda; /* w 2fda 2 */
    uint16_t w_2fdc; /* w 2fdc 2 */
    uint8_t unknown_2fde[128];
    uint32_t d_305e; /* w 305e 4 */
    uint32_t d_3062; /* w 3062 4 */
    uint32_t d_3066; /* w 3066 4 */
    uint16_t w_306a; /* w 306a 2 */
    uint16_t w_306c; /* w 306c 2 */
    uint16_t w_306e; /* w 306e 2 */
    uint16_t w_3070; /* w 3070 2 */
    uint16_t w_3072; /* w 3072 2 */
    uint32_t d_3074; /* w 3074 4 */
    uint32_t d_3078; /* w 3078 4 */
    uint8_t b_307c; /* w 307c 1 */
    uint8_t unknown_307d[1];
    uint16_t w_307e; /* w 307e 2 */
    uint16_t w_3080; /* w 3080 2 */
    uint16_t w_3082; /* w 3082 2 */
    uint16_t w_3084; /* w 3084 2 */
    uint16_t w_3086; /* w 3086 2 */
    uint16_t w_3088; /* w 3088 2 */
    uint16_t w_308a; /* w 308a 2 */
    uint16_t w_308c; /* w 308c 2 */
    uint16_t w_308e; /* w 308e 2 */
    uint16_t FloorInitPtr; /* w 3090 2 */
    uint16_t w_3092; /* w 3092 2 */
    uint8_t unknown_3094[2];
    uint16_t FloorHorizLinesPtr; /* w 3096 2 */
    uint16_t w_3098; /* w 3098 2 */
    uint8_t unknown_309a[2];
    uint16_t CeilingInitPtr; /* w 309c 2 */
    uint16_t w_309e; /* w 309e 2 */
    uint8_t unknown_30a0[2];
    uint16_t CeilingHorizLinesPtr; /* w 30a2 2 */
    uint16_t w_30a4; /* w 30a4 2 */
    uint8_t unknown_30a6[2];
    uint16_t Init3DPtr; /* w 30a8 2 */
    uint16_t w_30aa; /* w 30aa 2 */
    uint8_t unknown_30ac[2];
    uint16_t HorizLines3DPtr; /* w 30ae 2 */
    uint16_t w_30b0; /* w 30b0 2 */
    uint8_t unknown_30b2[2];
    uint16_t RayFloorInitPtr; /* w 30b4 2 */
    uint16_t w_30b6; /* w 30b6 2 */
    uint8_t unknown_30b8[2];
    uint16_t RayFloorHorizLinesPtr; /* w 30ba 2 */
    uint16_t w_30bc; /* w 30bc 2 */
    uint8_t unknown_30be[2];
    uint16_t RayCeilingInitPtr; /* w 30c0 2 */
    uint16_t w_30c2; /* w 30c2 2 */
    uint8_t unknown_30c4[2];
    uint16_t RayCeilingHorizLinesPtr; /* w 30c6 2 */
    uint16_t w_30c8; /* w 30c8 2 */
    uint8_t unknown_30ca[2];
    uint16_t w_30cc; /* w 30cc 2 */
    uint16_t w_30ce; /* w 30ce 2 */
    uint8_t unknown_30d0[192];
    uint16_t w_3190; /* w 3190 2 */
    uint16_t w_3192; /* w 3192 2 */
    uint16_t w_3194; /* w 3194 2 */
    uint16_t w_3196; /* w 3196 2 */
    uint16_t w_3198; /* w 3198 2 */
    uint16_t w_319a; /* w 319a 2 */
    uint16_t w_319c; /* w 319c 2 */
    uint16_t w_319e; /* w 319e 2 */
    uint8_t ProcTexturesProc[32];
    uint8_t ProcTexturesPtr[32];
    uint16_t PF_Scr; /* w 31e0 2 */
    uint16_t w_31e2; /* w 31e2 2 */
    uint8_t HDF_palen[768];
    uint16_t HDF_scr; /* w 34e4 2 */
    uint16_t w_34e6; /* w 34e6 2 */
    uint8_t CSF_palen[768];
    uint16_t CSF_scr; /* w 37e8 2 */
    uint16_t w_37ea; /* w 37ea 2 */
    uint16_t PLF_Scr; /* w 37ec 2 */
    uint16_t w_37ee; /* w 37ee 2 */
    uint16_t PB_Scr; /* w 37f0 2 */
    uint16_t w_37f2; /* w 37f2 2 */
    uint8_t unknown_37f4[2];
    uint16_t w_37f6; /* w 37f6 2 */
    uint16_t VRWD_StartRoom; /* w 37f8 2 */
    uint16_t w_37fa; /* w 37fa 2 */
    uint16_t w_37fc; /* w 37fc 2 */
    uint16_t w_37fe; /* w 37fe 2 */
    uint16_t w_3800; /* w 3800 2 */
    uint32_t d_3802; /* w 3802 4 */
    uint32_t d_3806; /* w 3806 4 */
    uint16_t w_380a; /* w 380a 2 */
    uint16_t w_380c; /* w 380c 2 */
    uint32_t d_380e; /* w 380e 4 */
    uint32_t d_3812; /* w 3812 4 */
    uint8_t MiniPtr[2];
    uint16_t w_3818; /* w 3818 2 */
    uint8_t unknown_381a[2];
    uint16_t w_381c; /* w 381c 2 */
    uint8_t unknown_381e[128];
    uint16_t w_389e; /* w 389e 2 */
    uint16_t w_38a0; /* w 38a0 2 */
    uint16_t w_38a2; /* w 38a2 2 */
    uint16_t w_38a4; /* w 38a4 2 */
    uint16_t w_38a6; /* w 38a6 2 */
    uint16_t w_38a8; /* w 38a8 2 */
    uint16_t w_38aa; /* w 38aa 2 */
    uint16_t TVA_LastFrameNr; /* w 38ac 2 */
    uint16_t TVA_LastRelTime; /* w 38ae 2 */
    uint16_t w_38b0; /* w 38b0 2 */
    uint16_t w_38b2; /* w 38b2 2 */
    uint16_t w_38b4; /* w 38b4 2 */
    uint16_t w_38b6; /* w 38b6 2 */
    uint32_t d_38b8; /* w 38b8 2 */ /* w 38b8 4 */
    uint16_t w_38bc; /* w 38bc 2 */
    uint32_t d_38be; /* w 38be 4 */
    uint32_t d_38c2; /* w 38c2 4 */
    uint32_t d_38c6; /* w 38c6 4 */
    uint16_t w_38ca; /* w 38ca 2 */
    uint16_t w_38cc; /* w 38cc 2 */
    uint8_t unknown_38ce[12];
    uint16_t w_38da; /* w 38da 2 */
    uint16_t w_38dc; /* w 38dc 2 */
    uint16_t w_38de; /* w 38de 2 */ /* w 38de 4 */
    uint16_t w_38e0; /* w 38e0 2 */ /* w 38e0 4 */
    uint16_t w_38e2; /* w 38e2 2 */
    uint16_t w_38e4; /* w 38e4 2 */ /* w 38e4 4 */
    uint16_t w_38e6; /* w 38e6 2 */ /* w 38e6 4 */
    uint16_t w_38e8; /* w 38e8 2 */
    uint16_t w_38ea; /* w 38ea 2 */
    uint16_t w_38ec; /* w 38ec 2 */
    uint16_t w_38ee; /* w 38ee 2 */
    uint16_t w_38f0; /* w 38f0 2 */
    uint32_t d_38f2; /* w 38f2 4 */
    uint32_t d_38f6; /* w 38f6 4 */
    uint32_t d_38fa; /* w 38fa 4 */
    uint32_t d_38fe; /* w 38fe 4 */
    uint32_t d_3902; /* w 3902 4 */
    uint32_t d_3906; /* w 3906 4 */
    uint8_t unknown_390a[24];
    uint32_t d_3922; /* w 3922 4 */
    uint32_t d_3926; /* w 3926 4 */
    uint32_t d_392a; /* w 392a 4 */
    uint8_t TestObj[4];
    uint32_t WallHitp1; /* w 3932 2 */ /* w 3932 4 */ /* w 3934 2 */
    uint32_t d_3936; /* w 3936 2 */ /* w 3936 4 */ /* w 3938 2 */
    uint32_t WallHitp2; /* w 393a 2 */ /* w 393a 4 */ /* w 393c 2 */
    uint32_t d_393e; /* w 393e 2 */ /* w 393e 4 */ /* w 3940 2 */
    uint32_t WallHitDistSqrL; /* w 3942 4 */
    uint32_t WallHitDistSqrH; /* w 3946 2 */ /* w 3946 4 */ /* w 3948 2 */
    uint32_t ObjHitp1; /* w 394a 2 */ /* w 394a 4 */ /* w 394c 2 */
    uint32_t d_394e; /* w 394e 2 */ /* w 394e 4 */ /* w 3950 2 */
    uint16_t ObjHitOfs; /* w 3952 2 */
    uint32_t ObjHitDistSqrL; /* w 3954 4 */
    uint32_t ObjHitDistSqrH; /* w 3958 2 */ /* w 3958 4 */ /* w 395a 2 */
    uint8_t LevDoneArr[10]; /* w 395c 1 */ /* w 395c 4 */ /* w 395d 1 */ /* w 395e 1 */ /* w 395f 1 */ /* w 3960 1 */ /* w 3960 4 */ /* w 3961 1 */ /* w 3962 1 */ /* w 3963 1 */ /* w 3964 1 */ /* w 3964 2 */ /* w 3965 1 */
    uint8_t LevReqArr[10]; /* w 3966 4 */ /* w 396a 4 */ /* w 396e 2 */
    uint8_t WallDoneArrPtr[2];
    uint16_t w_3972; /* w 3972 2 */
    uint16_t nWallDone; /* w 3974 2 */
    uint16_t CBgolv; /* w 3976 2 */
    uint16_t CBtak; /* w 3978 2 */
    uint16_t CBgy; /* w 397a 2 */ /* w 397a 4 */
    uint16_t w_397c; /* w 397c 2 */
    uint16_t CBty; /* w 397e 2 */ /* w 397e 4 */
    uint16_t w_3980; /* w 3980 2 */
    uint16_t CBHitLev; /* w 3982 2 */
    uint16_t CBHitRoom; /* w 3984 2 */
    uint16_t CBHitOffs; /* w 3986 2 */
    uint32_t CBx; /* w 3988 4 */
    uint32_t CBz; /* w 398c 4 */
    uint16_t CBError; /* w 3990 2 */
    uint32_t IL_a; /* w 3992 4 */
    uint32_t d_3996; /* w 3996 4 */
    uint32_t IL_v2; /* w 399a 4 */
    uint32_t d_399e; /* w 399e 4 */
    uint32_t IL_v1; /* w 39a2 4 */
    uint32_t d_39a6; /* w 39a6 4 */
    uint32_t d_39aa; /* w 39aa 4 */
    uint32_t IL_t; /* w 39ae 4 */
    uint32_t IL_s; /* w 39b2 4 */
    uint32_t In_p1; /* w 39b6 4 */
    uint32_t d_39ba; /* w 39ba 4 */
    uint32_t d_39be; /* w 39be 4 */
    uint32_t In_p2; /* w 39c2 4 */
    uint32_t d_39c6; /* w 39c6 4 */
    uint32_t d_39ca; /* w 39ca 4 */
    uint32_t IL_mint; /* w 39ce 4 */
    uint32_t IL_mins; /* w 39d2 4 */
    uint32_t IL_minlt; /* w 39d6 4 */
    uint32_t IL_minls; /* w 39da 4 */
    uint16_t IL_minllev; /* w 39de 2 */
    uint32_t IL_curgy; /* w 39e0 4 */
    uint32_t IL_curty; /* w 39e4 4 */
    uint16_t IL_curlev; /* w 39e8 2 */
    uint8_t IL_anywalltested; /* w 39ea 1 */
    uint8_t unknown_39eb[1];
    uint32_t IL_NIter; /* w 39ec 2 */ /* w 39ec 4 */
    uint32_t IL_HitPosY; /* w 39f0 4 */
    uint32_t IL_RelWallYpos; /* w 39f4 4 */
    uint32_t IL_RelWallMinYpos; /* w 39f8 4 */
    uint8_t IS_Color[2];
    uint16_t VRPH_PObj; /* w 39fe 2 */
    uint16_t w_3a00; /* w 3a00 2 */
    uint16_t VRPH_LastPObj; /* w 3a02 2 */
    uint16_t w_3a04; /* w 3a04 2 */
    uint32_t d_3a06; /* w 3a06 4 */
    uint32_t d_3a0a; /* w 3a0a 4 */
    uint32_t d_3a0e; /* w 3a0e 4 */
    uint16_t w_3a12; /* w 3a12 2 */
    uint16_t w_3a14; /* w 3a14 2 */
    uint16_t w_3a16; /* w 3a16 2 */
    uint32_t d_3a18; /* w 3a18 4 */
    uint32_t d_3a1c; /* w 3a1c 4 */
    uint32_t d_3a20; /* w 3a20 4 */
    uint32_t d_3a24; /* w 3a24 4 */
    uint32_t d_3a28; /* w 3a28 4 */
    uint32_t d_3a2c; /* w 3a2c 4 */
    uint32_t d_3a30; /* w 3a30 4 */
    uint32_t d_3a34; /* w 3a34 4 */
    uint32_t d_3a38; /* w 3a38 4 */
    uint32_t d_3a3c; /* w 3a3c 4 */
    uint32_t d_3a40; /* w 3a40 4 */
    uint32_t d_3a44; /* w 3a44 4 */
    uint16_t w_3a48; /* w 3a48 2 */
    uint8_t b_3a4a; /* w 3a4a 1 */
    uint8_t unknown_3a4b[1];
    uint32_t d_3a4c; /* w 3a4c 4 */
    uint32_t d_3a50; /* w 3a50 4 */
    uint8_t VROBJ_ObjBitmap[2]; /* w 3a54 2 */
    uint16_t w_3a56; /* w 3a56 2 */
    uint16_t VROBJ_AllertMap; /* w 3a58 2 */
    uint16_t w_3a5a; /* w 3a5a 2 */
    uint8_t VROBJ_AllertMapZLineUsed[128];
    uint16_t GlobData; /* w 3adc 2 */
    uint16_t w_3ade; /* w 3ade 2 */
    uint8_t G[2];
    uint16_t w_3ae2; /* w 3ae2 2 */
    uint8_t unknown_3ae4[2];
    uint16_t w_3ae6; /* w 3ae6 2 */
    uint8_t unknown_3ae8[2];
    uint16_t w_3aea; /* w 3aea 2 */
    uint16_t w_3aec; /* w 3aec 2 */
    uint16_t w_3aee; /* w 3aee 2 */
    uint8_t unknown_3af0[2];
    uint16_t w_3af2; /* w 3af2 2 */
    uint16_t w_3af4; /* w 3af4 2 */
    uint16_t w_3af6; /* w 3af6 2 */
    uint16_t w_3af8; /* w 3af8 2 */
    uint16_t w_3afa; /* w 3afa 2 */
    uint8_t unknown_3afc[8];
    uint16_t w_3b04; /* w 3b04 2 */
    uint16_t w_3b06; /* w 3b06 2 */
    uint16_t w_3b08; /* w 3b08 2 */
    uint16_t w_3b0a; /* w 3b0a 2 */
    uint8_t unknown_3b0c[496];
    uint16_t w_3cfc; /* w 3cfc 2 */
    uint8_t unknown_3cfe[1358]; /* w 3d83 1 */
    uint8_t b_424c; /* w 424c 1 */
    uint8_t unknown_424d[241];
    uint16_t w_433e; /* w 433e 2 */
    uint8_t unknown_4340[8640];
    uint16_t w_6500; /* w 6500 2 */
    uint16_t w_6502; /* w 6502 2 */
    uint8_t unknown_6504[4];
    uint16_t w_6508; /* w 6508 2 */
    uint8_t unknown_650a[2];
    uint16_t w_650c; /* w 650c 2 */
    uint8_t unknown_650e[2];
    uint16_t w_6510; /* w 6510 2 */
    uint8_t unknown_6512[2];
    uint16_t w_6514; /* w 6514 2 */
    uint16_t w_6516; /* w 6516 2 */
    uint8_t unknown_6518[256];
    uint16_t w_6618; /* w 6618 2 */
    uint16_t w_661a; /* w 661a 2 */
    uint16_t w_661c; /* w 661c 2 */
    uint16_t w_661e; /* w 661e 2 */
    uint16_t w_6620; /* w 6620 2 */
    uint16_t w_6622; /* w 6622 2 */
    uint16_t w_6624; /* w 6624 2 */
    uint16_t w_6626; /* w 6626 2 */
    uint16_t w_6628; /* w 6628 2 */
    uint16_t w_662a; /* w 662a 2 */
    uint16_t w_662c; /* w 662c 2 */
    uint16_t w_662e; /* w 662e 2 */
    uint16_t w_6630; /* w 6630 2 */
    uint16_t w_6632; /* w 6632 2 */
    uint16_t w_6634; /* w 6634 2 */ /* w 6634 4 */
    uint16_t w_6636; /* w 6636 2 */
    uint16_t w_6638; /* w 6638 2 */ /* w 6638 4 */
    uint16_t w_663a; /* w 663a 2 */
    uint16_t w_663c; /* w 663c 2 */ /* w 663c 4 */
    uint16_t w_663e; /* w 663e 2 */
    uint16_t w_6640; /* w 6640 2 */
    uint16_t w_6642; /* w 6642 2 */
    uint16_t w_6644; /* w 6644 2 */
    uint16_t w_6646; /* w 6646 2 */
    uint8_t unknown_6648[8];
    uint16_t w_6650; /* w 6650 2 */
    uint8_t b_6652; /* w 6652 1 */
    uint8_t unknown_6653[1];
    uint16_t w_6654; /* w 6654 2 */ /* w 6654 4 */
    uint16_t w_6656; /* w 6656 2 */
    uint16_t w_6658; /* w 6658 2 */ /* w 6658 4 */
    uint16_t w_665a; /* w 665a 2 */
    uint16_t w_665c; /* w 665c 2 */ /* w 665c 4 */
    uint16_t w_665e; /* w 665e 2 */
    uint16_t w_6660; /* w 6660 2 */
    uint8_t b_6662; /* w 6662 1 */
    uint8_t unknown_6663[1];
    uint16_t w_6664; /* w 6664 2 */
    uint16_t w_6666; /* w 6666 2 */
    uint8_t unknown_6668[2];
    uint16_t w_666a; /* w 666a 2 */
    uint16_t w_666c; /* w 666c 2 */
    uint16_t w_666e; /* w 666e 2 */
    uint16_t w_6670; /* w 6670 2 */
    uint16_t w_6672; /* w 6672 2 */
    uint16_t w_6674; /* w 6674 2 */
    uint8_t unknown_6676[2];
    uint16_t w_6678; /* w 6678 2 */
    uint16_t w_667a; /* w 667a 2 */
    uint8_t unknown_667c[4];
    uint16_t w_6680; /* w 6680 2 */
    uint16_t w_6682; /* w 6682 2 */
    uint8_t unknown_6684[512];
    uint16_t w_6884; /* w 6884 2 */
    uint16_t w_6886; /* w 6886 2 */
    uint16_t w_6888; /* w 6888 2 */
    uint16_t w_688a; /* w 688a 2 */
    uint8_t unknown_688c[2];
    uint16_t w_688e; /* w 688e 2 */
    uint16_t w_6890; /* w 6890 2 */
    uint16_t w_6892; /* w 6892 2 */
    uint16_t w_6894; /* w 6894 2 */
    uint16_t w_6896; /* w 6896 2 */
    uint16_t w_6898; /* w 6898 2 */
    uint16_t w_689a; /* w 689a 2 */
    uint16_t w_689c; /* w 689c 2 */
    uint8_t unknown_689e[2];
    uint16_t w_68a0; /* w 68a0 2 */
    uint16_t w_68a2; /* w 68a2 2 */
    uint16_t w_68a4; /* w 68a4 2 */
    uint16_t w_68a6; /* w 68a6 2 */
    uint16_t w_68a8; /* w 68a8 2 */
    uint16_t w_68aa; /* w 68aa 2 */
    uint8_t unknown_68ac[56];
    uint8_t CylMapSeg[40];
    uint16_t RoomList; /* w 690c 2 */
    uint16_t w_690e; /* w 690e 2 */
    uint16_t SprDefPtr; /* w 6910 2 */
    uint16_t w_6912; /* w 6912 2 */
    uint8_t Obj[2];
    uint16_t w_6916; /* w 6916 2 */
    uint8_t ExtObj[2];
    uint16_t w_691a; /* w 691a 2 */
    uint16_t LinearScreenPtr; /* w 691c 2 */
    uint16_t w_691e; /* w 691e 2 */
    uint8_t CamP[4];
    uint8_t CamL[4];
    uint8_t Cam_HashPtr[2];
    uint16_t w_692a; /* w 692a 2 */
    uint16_t Cam_PointsPtr; /* w 692c 2 */
    uint16_t w_692e; /* w 692e 2 */
    uint16_t Cam_PntOfsPtr; /* w 6930 2 */
    uint16_t w_6932; /* w 6932 2 */
    uint8_t Cam_LinesPtr[2];
    uint16_t w_6936; /* w 6936 2 */
    uint8_t NRoom[20];
    uint8_t W_List[2560];
    uint8_t PP_List[2560];
    uint8_t P_List[2560];
    uint8_t NPoints[1280];
    uint8_t RoomBSP[40];
    uint8_t ZoneNO[20];
    uint8_t BmpWalls[40];
    uint8_t Cells[40];
    uint8_t BSPTree[40];
    uint8_t Sectors[40];
    uint8_t EventWalls[2];
    uint16_t w_8d2a; /* w 8d2a 2 */
    uint8_t RoomSortList[130];
    uint8_t GroundCode[6];
    uint8_t DrawZLine[6];
    uint8_t GroundObjTab[320];
    uint16_t WallAttr; /* w 8efa 2 */
    uint8_t Ground[2];
    uint16_t w_8efe; /* w 8efe 2 */
    uint16_t FloorMaps; /* w 8f00 2 */
    uint16_t w_8f02; /* w 8f02 2 */
    uint16_t TiltMaps; /* w 8f04 2 */
    uint16_t w_8f06; /* w 8f06 2 */
    uint8_t VecMaps[4];
    uint8_t VecInfo[4];
    uint8_t YMovePtr[2];
    uint16_t w_8f12; /* w 8f12 2 */
    uint8_t FloorXCrd[1200];
    uint32_t RndProc; /* w 93c4 4 */
    uint16_t AntPolys; /* w 93c8 2 */
    uint16_t AntWalls; /* w 93ca 2 */
    uint16_t AntFloors; /* w 93cc 2 */
    uint8_t MaxHLine[2];
    uint8_t ObjUsedListPtr[2];
    uint16_t w_93d2; /* w 93d2 2 */
    uint8_t Prg[512];
    uint8_t PrgInfo[768];
    uint8_t Pal[4];
    uint16_t ObjDescr; /* w 98d8 2 */
    uint16_t w_98da; /* w 98da 2 */
    uint8_t VRR_HDVptr[4];
    uint8_t NilFloorTile[4];
    uint8_t Tinys[4];
    uint16_t VecMapFirstSeg; /* w 98e8 2 */
    uint8_t SprFirstSeg[2];
    uint8_t CylMapFiln[4];
    uint8_t PlayerEventBuff[4];
    uint16_t VRVEC_Code; /* w 98f4 2 */
    uint16_t w_98f6; /* w 98f6 2 */
    uint16_t w_98f8; /* w 98f8 2 */
    uint16_t VRVEC_FrameInit; /* w 98fa 2 */
    uint16_t w_98fc; /* w 98fc 2 */
    uint16_t w_98fe; /* w 98fe 2 */
    uint16_t VRVEC_DrawObj32; /* w 9900 2 */
    uint16_t w_9902; /* w 9902 2 */
    uint16_t w_9904; /* w 9904 2 */
    uint16_t VRVEC_SetScreenModulo; /* w 9906 2 */
    uint16_t w_9908; /* w 9908 2 */
    uint16_t w_990a; /* w 990a 2 */
    uint16_t VRVEC_RotateLamps; /* w 990c 2 */
    uint16_t w_990e; /* w 990e 2 */
    uint16_t w_9910; /* w 9910 2 */
    uint16_t VRVEC_Indata; /* w 9912 2 */
    uint16_t w_9914; /* w 9914 2 */
    uint16_t VRVEC_HDVArr; /* w 9916 2 */
    uint16_t w_9918; /* w 9918 2 */
    uint16_t VRVEC_nHDV; /* w 991a 2 */
    uint8_t ArctanPtr[2];
    uint16_t w_991e; /* w 991e 2 */
    uint16_t VG; /* w 9920 2 */
    uint32_t d_9922; /* w 9922 2 */ /* w 9922 4 */
    uint16_t w_9926; /* w 9926 2 */
    uint16_t w_9928; /* w 9928 2 */
    uint16_t w_992a; /* w 992a 2 */
    uint16_t w_992c; /* w 992c 2 */
    uint8_t unknown_992e[42];
    uint8_t PMVG_FntInfo[128];
    uint16_t PMVG_FntOutBuf; /* w 99d8 2 */ /* w 99d8 4 */
    uint16_t w_99da; /* w 99da 2 */
    uint8_t unknown_99dc[1280];
    uint16_t VESA_ModeNr; /* w 9edc 2 */
    uint16_t VESA_Info; /* w 9ede 2 */
    uint16_t w_9ee0; /* w 9ee0 2 */
    uint8_t unknown_9ee2[258];
    uint8_t VESA_ModeInfo[4];
    uint16_t w_9fe8; /* w 9fe8 2 */
    uint8_t unknown_9fea[250]; /* w 9ff4 2 */
    uint16_t VESA_LastBank; /* w a0e4 2 */
    uint32_t VESA_Modulo; /* w a0e6 2 */ /* w a0e6 4 */ /* w a0e8 2 */
    uint16_t VMMActiveMem; /* w a0ea 2 */ /* w a0ea 4 */
    uint16_t w_a0ec; /* w a0ec 2 */
    uint16_t VMMSize; /* w a0ee 2 */
    uint16_t w_a0f0; /* w a0f0 2 */
    uint16_t w_a0f2; /* w a0f2 2 */
    uint32_t d_a0f4; /* w a0f4 4 */
    uint8_t unknown_a0f8[122];
    uint16_t w_a172; /* w a172 2 */
    uint8_t unknown_a174[66];
    uint16_t w_a1b6; /* w a1b6 2 */
    uint8_t unknown_a1b8[2];
    uint16_t w_a1ba; /* w a1ba 2 */
    uint16_t w_a1bc; /* w a1bc 2 */
    uint16_t w_a1be; /* w a1be 2 */
    uint16_t w_a1c0; /* w a1c0 2 */
    uint16_t w_a1c2; /* w a1c2 2 */
    uint16_t w_a1c4; /* w a1c4 2 */
    uint16_t w_a1c6; /* w a1c6 2 */
    uint16_t w_a1c8; /* w a1c8 2 */
    uint16_t w_a1ca; /* w a1ca 2 */
    uint16_t w_a1cc; /* w a1cc 2 */
    uint16_t w_a1ce; /* w a1ce 2 */ /* w a1ce 4 */
    uint16_t w_a1d0; /* w a1d0 2 */
    uint32_t d_a1d2; /* w a1d2 2 */ /* w a1d2 4 */
    uint16_t w_a1d6; /* w a1d6 2 */
    uint8_t Song[2];
    uint16_t w_a1da; /* w a1da 2 */
    uint8_t SB_Driver[46]; /* w a1f0 2 */ /* w a1f4 2 */ /* w a1f6 2 */ /* w a1f8 2 */ /* w a1fa 2 */ /* w a1fc 2 */
    uint8_t SB_Digi[20];
    uint8_t SB_MIDI[6];
    uint8_t GUS_Driver[60]; /* w a238 2 */ /* w a23a 2 */ /* w a23c 2 */ /* w a242 2 */ /* w a250 2 */ /* w a252 2 */ /* w a256 2 */ /* w a258 2 */ /* w a25a 2 */
    uint8_t GUS_Digi[16];
    uint8_t GUS_Wave[36]; /* w a288 2 */ /* w a28a 2 */
    uint8_t GUS_MIDI[6];
    uint8_t Mix_Wave[58];
    uint8_t None_Driver[20];
    uint8_t None_Digi[16];
    uint8_t None_Wave[26]; /* w a310 2 */
    uint8_t None_MIDI[10]; /* w a318 2 */ /* w a318 4 */ /* w a31a 2 */
    uint8_t LoadPath[68]; /* w a31c 1 */
    uint8_t DefaultDir[68];
    uint8_t AllDrives; /* w a3a4 1 */
    uint8_t unknown_a3a5[27];
    uint8_t KBBuff[64];
    uint8_t KBBuffTime[128];
    uint8_t OldMouseInt1c[4];
    uint8_t OneFrameTime[2];
    uint8_t CurrPal[768];
    uint8_t PageSegmArr[16];
    uint16_t Sin32767; /* w a796 2 */
    uint16_t w_a798; /* w a798 2 */
    uint16_t Cos32767; /* w a79a 2 */
    uint16_t w_a79c; /* w a79c 2 */
    uint16_t MemBase; /* w a79e 2 */
    uint16_t w_a7a0; /* w a7a0 2 */
    uint16_t MemSize; /* w a7a2 2 */
    uint16_t w_a7a4; /* w a7a4 2 */
    uint16_t MemUsed; /* w a7a6 2 */
    uint16_t w_a7a8; /* w a7a8 2 */
    uint16_t ExpandHeap; /* w a7aa 2 */
    uint16_t w_a7ac; /* w a7ac 2 */
    uint16_t ShrinkHeap; /* w a7ae 2 */
    uint16_t w_a7b0; /* w a7b0 2 */
    uint8_t unknown_a7b2[72];
    uint16_t w_a7fa; /* w a7fa 2 */
    uint16_t w_a7fc; /* w a7fc 2 */
    uint8_t unknown_a7fe[6];
    uint16_t w_a804; /* w a804 2 */
    uint16_t w_a806; /* w a806 2 */
    uint16_t w_a808; /* w a808 2 */
    uint16_t w_a80a; /* w a80a 2 */
    uint16_t w_a80c; /* w a80c 2 */
    uint16_t w_a80e; /* w a80e 2 */
    uint16_t w_a810; /* w a810 2 */
    uint16_t w_a812; /* w a812 2 */
    uint8_t unknown_a814[14]; /* w a814 2 */ /* w a816 2 */ /* w a818 2 */ /* w a81a 2 */
    uint16_t w_a822; /* w a822 2 */
    uint16_t ExDS; /* w a824 2 */
    uint16_t ExES; /* w a826 2 */
    uint16_t ExFS; /* w a828 2 */
    uint16_t ExGS; /* w a82a 2 */
    uint16_t ExCS; /* w a82c 2 */
    uint16_t ExSS; /* w a82e 2 */
    uint16_t ExRMCS; /* w a830 2 */
    uint16_t ExIP; /* w a832 2 */
    uint16_t ExAX; /* w a834 2 */
    uint16_t w_a836; /* w a836 2 */
    uint16_t ExBX; /* w a838 2 */
    uint16_t w_a83a; /* w a83a 2 */
    uint16_t ExCX; /* w a83c 2 */
    uint16_t w_a83e; /* w a83e 2 */
    uint16_t ExDX; /* w a840 2 */
    uint16_t w_a842; /* w a842 2 */
    uint16_t ExSI; /* w a844 2 */
    uint16_t w_a846; /* w a846 2 */
    uint16_t ExDI; /* w a848 2 */
    uint16_t w_a84a; /* w a84a 2 */
    uint16_t ExBP; /* w a84c 2 */
    uint16_t w_a84e; /* w a84e 2 */
    uint16_t ExSP; /* w a850 2 */
    uint16_t w_a852; /* w a852 2 */
    uint16_t ExCSLen; /* w a854 2 */
    uint16_t w_a856; /* w a856 2 */
    uint16_t ExDSLen; /* w a858 2 */
    uint16_t w_a85a; /* w a85a 2 */
    uint16_t ExESLen; /* w a85c 2 */
    uint16_t w_a85e; /* w a85e 2 */
    uint16_t ExFSLen; /* w a860 2 */
    uint16_t w_a862; /* w a862 2 */
    uint16_t ExGSLen; /* w a864 2 */
    uint16_t w_a866; /* w a866 2 */
    uint16_t ExSSLen; /* w a868 2 */
    uint16_t w_a86a; /* w a86a 2 */
    uint16_t ExCSAdr; /* w a86c 2 */
    uint16_t w_a86e; /* w a86e 2 */
    uint16_t ExDSAdr; /* w a870 2 */
    uint16_t w_a872; /* w a872 2 */
    uint16_t ExESAdr; /* w a874 2 */
    uint16_t w_a876; /* w a876 2 */
    uint16_t ExFSAdr; /* w a878 2 */
    uint16_t w_a87a; /* w a87a 2 */
    uint16_t ExGSAdr; /* w a87c 2 */
    uint16_t w_a87e; /* w a87e 2 */
    uint16_t ExSSAdr; /* w a880 2 */
    uint16_t w_a882; /* w a882 2 */
    uint16_t ExCSTyp; /* w a884 2 */
    uint16_t ExDSTyp; /* w a886 2 */
    uint16_t ExESTyp; /* w a888 2 */
    uint16_t ExFSTyp; /* w a88a 2 */
    uint16_t ExGSTyp; /* w a88c 2 */
    uint16_t ExSSTyp; /* w a88e 2 */
    uint16_t ExFlags; /* w a890 2 */
    uint16_t w_a892; /* w a892 2 */
    uint16_t ExNO; /* w a894 2 */
    uint8_t ExERR[2];
    uint8_t DataFileName; /* w a898 1 */
    uint8_t unknown_a899[79];
    uint8_t ErrName; /* w a8e8 1 */
    uint8_t unknown_a8e9[81];
    uint8_t S[8];
    uint16_t w_a942; /* w a942 2 */
    uint16_t w_a944; /* w a944 2 */
    uint16_t w_a946; /* w a946 2 */
    uint8_t unknown_a948[14];
    uint16_t w_a956; /* w a956 2 */
    uint16_t w_a958; /* w a958 2 */
    uint16_t w_a95a; /* w a95a 2 */
    uint16_t w_a95c; /* w a95c 2 */
    uint16_t w_a95e; /* w a95e 2 */
    uint8_t unknown_a960[8];
    uint16_t w_a968; /* w a968 2 */
    uint16_t w_a96a; /* w a96a 2 */
    uint16_t w_a96c; /* w a96c 2 */
    uint16_t w_a96e; /* w a96e 2 */
    uint8_t unknown_a970[10]; /* w a976 2 */
    uint16_t w_a97a; /* w a97a 2 */
    uint8_t unknown_a97c[248]; /* w a97c 2 */
    uint16_t w_aa74; /* w aa74 2 */
    uint8_t Regs; /* w aa76 1 */ /* w aa76 2 */
    uint8_t b_aa77; /* w aa77 1 */
    uint8_t b_aa78; /* w aa78 1 */ /* w aa78 2 */
    uint8_t b_aa79; /* w aa79 1 */
    uint16_t w_aa7a; /* w aa7a 2 */
    uint16_t w_aa7c; /* w aa7c 1 */ /* w aa7c 2 */
    uint16_t w_aa7e; /* w aa7e 2 */
    uint16_t w_aa80; /* w aa80 2 */
    uint16_t w_aa82; /* w aa82 2 */
    uint16_t w_aa84; /* w aa84 2 */
    uint16_t w_aa86; /* w aa86 2 */
    uint16_t w_aa88; /* w aa88 2 */
    uint8_t StackSize[2]; /* w aa8a 2 */
    uint16_t GDT; /* w aa8c 2 */
    uint16_t w_aa8e; /* w aa8e 2 */
    uint16_t OldGDT; /* w aa90 2 */
    uint16_t w_aa92; /* w aa92 2 */
    uint16_t IDT; /* w aa94 2 */
    uint16_t w_aa96; /* w aa96 2 */
    uint16_t OldIDT; /* w aa98 2 */
    uint16_t w_aa9a; /* w aa9a 2 */
    uint16_t PSP; /* w aa9c 2 */
    uint16_t w_aa9e; /* w aa9e 2 */
    uint16_t OldPSP; /* w aaa0 2 */
    uint16_t w_aaa2; /* w aaa2 2 */
    uint16_t Env; /* w aaa4 2 */
    uint16_t w_aaa6; /* w aaa6 2 */
    uint16_t OldEnv; /* w aaa8 2 */
    uint16_t w_aaaa; /* w aaaa 2 */
    uint16_t TotalMem; /* w aaac 2 */
    uint16_t w_aaae; /* w aaae 2 */
    uint8_t MemList[64]; /* w aab0 2 */ /* w aab2 2 */
    uint16_t ExceptionProcList; /* w aaf0 2 */
    uint16_t w_aaf2; /* w aaf2 2 */
    uint8_t unknown_aaf4[40];
    uint16_t w_ab1c; /* w ab1c 2 */
    uint16_t w_ab1e; /* w ab1e 2 */
    uint8_t unknown_ab20[4];
    uint16_t w_ab24; /* w ab24 2 */
    uint16_t w_ab26; /* w ab26 2 */
    uint8_t unknown_ab28[72];
    uint8_t BreakHandler[4];
    uint8_t RuntimeHandler[4];
    uint16_t OutBuff; /* w ab78 2 */
    uint16_t w_ab7a; /* w ab7a 2 */
    uint16_t RealOutBuff; /* w ab7c 2 */
    uint16_t w_ab7e; /* w ab7e 2 */
    uint8_t RealDSeg[2];
    uint8_t RealCSeg[2];
    uint16_t RealSSeg; /* w ab84 2 */
    uint16_t RealDMAPtr; /* w ab86 2 */
    uint16_t w_ab88; /* w ab88 2 */
    uint16_t DMAPtr; /* w ab8a 2 */
    uint16_t w_ab8c; /* w ab8c 2 */
    uint8_t unknown_ab8e[64];
    uint16_t w_abce; /* w abce 2 */
    uint16_t w_abd0; /* w abd0 2 */
    uint16_t w_abd2; /* w abd2 2 */
    uint16_t w_abd4; /* w abd4 2 */
    uint8_t unknown_abd6[24];
    uint16_t w_abee; /* w abee 2 */
    uint16_t w_abf0; /* w abf0 2 */
    uint16_t w_abf2; /* w abf2 2 */
    uint16_t w_abf4; /* w abf4 2 */
    uint8_t unknown_abf6[692]; /* w ae7e 2 */ /* w ae82 2 */ /* w aea8 2 */
    uint8_t b_aeaa; /* w aeaa 1 */
    uint8_t unknown_aeab[19];
    uint16_t w_aebe; /* w aebe 2 */
    uint8_t unknown_aec0[70]; /* w aedc 1 */ /* w aede 2 */ /* w aee0 2 */ /* w aee6 2 */
    uint16_t w_af06; /* w af06 2 */
    uint8_t unknown_af08[442]; /* w af10 4 */ /* w af18 1 */ /* w b0b8 1 */ /* w b0be 2 */ /* w b0c0 2 */
    uint8_t Input[256];
    uint8_t Output[12];
    uint16_t w_b1ce; /* w b1ce 2 */
    uint16_t w_b1d0; /* w b1d0 2 */
    uint8_t unknown_b1d2[4];
    uint16_t w_b1d6; /* w b1d6 2 */
    uint16_t w_b1d8; /* w b1d8 2 */
    uint16_t w_b1da; /* w b1da 2 */
    uint16_t w_b1dc; /* w b1dc 2 */
    uint8_t unknown_b1de[228];
    uint8_t SaveInt00[4];
    uint8_t SaveInt02[4];
    uint8_t SaveInt1B[4];
    uint8_t SaveInt21[4];
    uint8_t SaveInt23[4];
    uint8_t SaveInt24[4];
    uint8_t SaveInt34[4];
    uint8_t SaveInt35[4];
    uint8_t SaveInt36[4];
    uint8_t SaveInt37[4];
    uint8_t SaveInt38[4];
    uint8_t SaveInt39[4];
    uint8_t SaveInt3A[4];
    uint8_t SaveInt3B[4];
    uint8_t SaveInt3C[4];
    uint8_t SaveInt3D[4];
    uint8_t SaveInt3E[4];
    uint8_t SaveInt3F[4];
    uint8_t SaveInt75[6]; /* w b30e 2 */
};
#pragma pack(pop)
extern DataSeg g;
