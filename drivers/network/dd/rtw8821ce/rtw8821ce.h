/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     Driver definitions for the RTL8821CE PCIe wireless adapter
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 */

#pragma once

#include <ntddk.h>
#include <ndis.h>
#include <windot11.h>
#include <nwifi_sae.h>

#include "reg.h"

#define RTW_TAG                         'C12R'

#define RTW_ADDRESS_LENGTH              6
#define RTW_EFUSE_PHYSICAL_SIZE         512
#define RTW_EFUSE_LOGICAL_SIZE          512
#define RTW_EFUSE_PROTECT_SIZE          96
#define RTW_EFUSE_PCIE_MAC_OFFSET       0xD0
#define RTW_EFUSE_XTAL_OFFSET           0xB9
#define RTW_EFUSE_THERMAL_OFFSET        0xBA
#define RTW_EFUSE_BOARD_OPT_OFFSET      0xC1
#define RTW_EFUSE_RFE_OFFSET            0xCA
#define RTW_EFUSE_TX_BBSWING_2G_OFFSET  0xC6
#define RTW_EFUSE_TX_BBSWING_5G_OFFSET  0xC7

#define RTW_FIRMWARE_PATH               L"\\SystemRoot\\System32\\drivers\\realtek\\rtw8821c_fw.bin"
#define RTW_FIRMWARE_MAX_SIZE           (1024 * 1024)
#define RTW_FW_HDR_SIZE                 64
#define RTW_FW_HDR_CHKSUM_SIZE          8
#define RTW_FW_SIGNATURE_8821C          0x8821

#define RTW_TX_PKT_DESC_SIZE            48
#define RTW_TX_BUF_DESC_SIZE            16
#define RTW_RX_PKT_DESC_SIZE            24
#define RTW_RX_BUF_DESC_SIZE            8

#define RTW_TX_RING_BE_LEN              32
#define RTW_TX_RING_MGMT_LEN            16
#define RTW_TX_RING_BCN_LEN             2
#define RTW_TX_RING_H2C_LEN             8
#define RTW_TX_RING_MAX_LEN             32
#define RTW_RX_RING_LEN                 128

#define RTW_TX_SLOT_BUF_SIZE            4096
#define RTW_RX_SLOT_BUF_SIZE            4096

#define RTW_MTU_SIZE                    1500
#define RTW_MAX_80211_FRAME             2346
#define RTW_MAX_BSS                     48
#define RTW_MAX_IE_BYTES                768
#define RTW_TX_QUEUE_DEPTH              64
#define RTW_RX_QUEUE_DEPTH              128
#define RTW_LINK_SPEED_BPS              54000000ULL
#define RTW_DEFAULT_RSSI                (-60)

#define DOT11_HEADER_LENGTH             24
#define DOT11_FCS_LENGTH                4
#define DOT11_FC0_TYPE_MASK             0x0C
#define DOT11_FC0_TYPE_MGMT             0x00
#define DOT11_FC0_TYPE_CTRL             0x04
#define DOT11_FC0_TYPE_DATA             0x08
#define DOT11_FC0_SUBTYPE_MASK          0xF0
#define DOT11_FC0_SUBTYPE_ASSOC_REQ     0x00
#define DOT11_FC0_SUBTYPE_ASSOC_RESP    0x10
#define DOT11_FC0_SUBTYPE_PROBE_REQ     0x40
#define DOT11_FC0_SUBTYPE_PROBE_RESP    0x50
#define DOT11_FC0_SUBTYPE_BEACON        0x80
#define DOT11_FC0_SUBTYPE_DISASSOC      0xA0
#define DOT11_FC0_SUBTYPE_AUTH          0xB0
#define DOT11_FC0_SUBTYPE_DEAUTH        0xC0
#define DOT11_FC0_SUBTYPE_ACTION        0xD0
#define DOT11_QOS_SUBTYPE               0x80
#define DOT11_FC1_TODS                  0x01
#define DOT11_FC1_FROMDS                0x02
#define DOT11_FC1_PROTECTED             0x40

#define DOT11_IE_SSID                   0
#define DOT11_IE_RATES                  1
#define DOT11_IE_DS_PARAMS              3
#define DOT11_IE_RSN                    48
#define DOT11_IE_EXT_RATES              50

#define RTW_TXQ_BE                      0
#define RTW_TXQ_MGMT                    1
#define RTW_TXQ_BCN                     2
#define RTW_TXQ_H2C                     3
#define RTW_TXQ_COUNT                   4

#define RTW_QSEL_BE                     0
#define RTW_QSEL_BEACON                 16
#define RTW_QSEL_HIGH                   17
#define RTW_QSEL_MGMT                   18
#define RTW_QSEL_H2C                    19

#define RTW_RATE_CCK1M                  0x00
#define RTW_RATE_OFDM6M                 0x04
#define RTW_RATE_OFDM24M                0x08

#define RTW_BW_20M                      0
#define RTW_BW_40M                      1
#define RTW_BW_80M                      2

typedef enum _RTW_LINK_STATE
{
    RtwLinkIdle = 0,
    RtwLinkAuthenticating,
    RtwLinkAssociating,
    RtwLinkAssociated
} RTW_LINK_STATE;

typedef struct _RTW_PWR_SEQ_CMD
{
    USHORT Offset;
    UCHAR CutMask;
    UCHAR IntfMask;
    UCHAR Base;
    UCHAR Cmd;
    UCHAR Mask;
    UCHAR Value;
} RTW_PWR_SEQ_CMD, *PRTW_PWR_SEQ_CMD;

#pragma pack(push, 1)

typedef struct _RTW88_TXBD_SEG
{
    USHORT BufSize;
    USHORT PsbLen;
    ULONG DmaAddr;
} RTW88_TXBD_SEG, *PRTW88_TXBD_SEG;

typedef struct _RTW88_TXBD
{
    RTW88_TXBD_SEG Seg[2];
} RTW88_TXBD, *PRTW88_TXBD;

typedef struct _RTW88_RXBD
{
    USHORT BufSize;
    USHORT TotalPktSize;
    ULONG DmaAddr;
} RTW88_RXBD, *PRTW88_RXBD;

typedef struct _RTW88_TX_DESC
{
    ULONG W0;
    ULONG W1;
    ULONG W2;
    ULONG W3;
    ULONG W4;
    ULONG W5;
    ULONG W6;
    ULONG W7;
    ULONG W8;
    ULONG W9;
    ULONG W10;
    ULONG W11;
} RTW88_TX_DESC, *PRTW88_TX_DESC;

typedef struct _RTW88_RX_DESC
{
    ULONG W0;
    ULONG W1;
    ULONG W2;
    ULONG W3;
    ULONG W4;
    ULONG W5;
} RTW88_RX_DESC, *PRTW88_RX_DESC;

typedef struct _RTW88_FW_HDR
{
    USHORT Signature;
    UCHAR Category;
    UCHAR Function;
    USHORT Version;
    UCHAR Subversion;
    UCHAR Subindex;
    ULONG Reserved0;
    ULONG Feature;
    UCHAR Month;
    UCHAR Day;
    UCHAR Hour;
    UCHAR Minute;
    USHORT Year;
    USHORT Reserved3;
    UCHAR MemUsage;
    UCHAR Reserved4[3];
    USHORT H2cFmtVer;
    USHORT Reserved5;
    ULONG DmemAddr;
    ULONG DmemSize;
    ULONG Reserved6;
    ULONG Reserved7;
    ULONG ImemSize;
    ULONG EmemSize;
    ULONG EmemAddr;
    ULONG ImemAddr;
} RTW88_FW_HDR, *PRTW88_FW_HDR;

#pragma pack(pop)

C_ASSERT(sizeof(RTW88_TXBD) == RTW_TX_BUF_DESC_SIZE);
C_ASSERT(sizeof(RTW88_RXBD) == RTW_RX_BUF_DESC_SIZE);
C_ASSERT(sizeof(RTW88_TX_DESC) == RTW_TX_PKT_DESC_SIZE);
C_ASSERT(sizeof(RTW88_RX_DESC) == RTW_RX_PKT_DESC_SIZE);
C_ASSERT(sizeof(RTW88_FW_HDR) == RTW_FW_HDR_SIZE);

typedef struct _RTW_PCI_TX_RING
{
    PUCHAR DescVa;
    NDIS_PHYSICAL_ADDRESS DescPa;
    PUCHAR SlotVa[RTW_TX_RING_MAX_LEN];
    NDIS_PHYSICAL_ADDRESS SlotPa[RTW_TX_RING_MAX_LEN];
    ULONG Len;
    ULONG Wp;
    ULONG Rp;
    ULONG DesaReg;
    ULONG NumReg;
    ULONG IdxReg;
} RTW_PCI_TX_RING, *PRTW_PCI_TX_RING;

typedef struct _RTW_PCI_RX_RING
{
    PUCHAR DescVa;
    NDIS_PHYSICAL_ADDRESS DescPa;
    PUCHAR SlotVa[RTW_RX_RING_LEN];
    NDIS_PHYSICAL_ADDRESS SlotPa[RTW_RX_RING_LEN];
    ULONG Len;
    ULONG Rp;
} RTW_PCI_RX_RING, *PRTW_PCI_RX_RING;

typedef struct _RTW_BSS
{
    BOOLEAN Valid;
    UCHAR Bssid[RTW_ADDRESS_LENGTH];
    UCHAR Ssid[DOT11_SSID_MAX_LENGTH];
    ULONG SsidLength;
    ULONG Channel;
    USHORT BeaconInterval;
    USHORT Capability;
    LONG Rssi;
    ULONGLONG Timestamp;
    LARGE_INTEGER LastSeen;
    ULONG IeLength;
    UCHAR Ies[RTW_MAX_IE_BYTES];
} RTW_BSS, *PRTW_BSS;

typedef struct _RTW_ADAPTER
{
    NDIS_HANDLE MiniportAdapterHandle;
    NDIS_HANDLE DmaHandle;
    NDIS_HANDLE InterruptHandle;
    NDIS_HANDLE RxNblPool;

    NDIS_PHYSICAL_ADDRESS MmioPhysAddr;
    ULONG MmioLength;
    PUCHAR MmioBase;

    NDIS_SPIN_LOCK Lock;
    NDIS_SPIN_LOCK TxQueueLock;
    FAST_MUTEX TxLock;
    FAST_MUTEX RxLock;

    RTW_PCI_TX_RING TxRings[RTW_TXQ_COUNT];
    RTW_PCI_RX_RING RxRing;
    ULONG IrqMask0;
    ULONG IrqMask1;
    BOOLEAN InterruptRegistered;
    BOOLEAN IrqEnabled;

    UCHAR CutVersion;
    UCHAR RfeOption;
    BOOLEAN RfeBtg;
    UCHAR CrystalCap;
    UCHAR TxBbSwing2G;
    UCHAR TxBbSwing5G;
    ULONG ChParam[3];

    BOOLEAN PowerOn;
    BOOLEAN FirmwareRunning;
    BOOLEAN RadioOn;
    BOOLEAN DataPathRunning;
    BOOLEAN Halting;
    BOOLEAN IoError;

    PUCHAR Firmware;
    ULONG FirmwareLength;

    UCHAR PermanentAddress[RTW_ADDRESS_LENGTH];
    UCHAR CurrentAddress[RTW_ADDRESS_LENGTH];

    ULONG OperationMode;
    DOT11_PHY_TYPE CurrentPhyType;
    ULONG PacketFilter;
    ULONG CurrentChannel;
    ULONG RtsThreshold;
    ULONG FragmentationThreshold;
    BOOLEAN AutoConfigEnabled;

    DOT11_AUTH_ALGORITHM AuthAlgorithm;
    DOT11_CIPHER_ALGORITHM UnicastCipher;
    DOT11_CIPHER_ALGORITHM MulticastCipher;
    DOT11_BSS_TYPE DesiredBssType;
    UCHAR DesiredSsid[DOT11_SSID_MAX_LENGTH];
    ULONG DesiredSsidLength;
    BOOLEAN HasDesiredBssid;
    UCHAR DesiredBssid[RTW_ADDRESS_LENGTH];

    RTW_LINK_STATE LinkState;
    UCHAR CurrentBssid[RTW_ADDRESS_LENGTH];
    USHORT AssociationId;
    USHORT SequenceNumber;
    UCHAR AssocRequestIes[512];
    ULONG AssocRequestIeLength;
    UCHAR AssocResponseIes[512];
    ULONG AssocResponseIeLength;

    BOOLEAN SoftwareCrypto;
    BOOLEAN PairwiseKeyValid;
    UCHAR PairwiseKey[16];
    ULONGLONG TxPn;
    ULONGLONG RxPn;
    BOOLEAN GroupKeyValid[4];
    UCHAR GroupKey[4][16];
    ULONGLONG GroupRxPn[4];
    ULONG DefaultKeyId;

    RTW_BSS BssTable[RTW_MAX_BSS];

    KEVENT CommandEvent;
    KEVENT CommandStopped;
    PETHREAD CommandThread;
    BOOLEAN CommandStop;
    BOOLEAN ScanPending;
    BOOLEAN ConnectPending;
    BOOLEAN DisconnectPending;
    BOOLEAN ResetPending;
    KEVENT AssocEvent;
    USHORT LastAuthStatus;
    USHORT LastAssocStatus;

    KEVENT WorkerEvent;
    KEVENT WorkerStopped;
    PETHREAD WorkerThread;
    BOOLEAN WorkerStop;

    PNET_BUFFER_LIST TxQueueHead;
    PNET_BUFFER_LIST TxQueueTail;
    LONG TxPending;
    LONG RxPending;

    ULONG64 TxOk;
    ULONG64 TxError;
    ULONG64 TxBytes;
    ULONG64 RxOk;
    ULONG64 RxError;
    ULONG64 RxBytes;
} RTW_ADAPTER, *PRTW_ADAPTER;

static __inline USHORT RtwLe16(_In_reads_bytes_(2) const UCHAR *p)
{
    return (USHORT)((USHORT)p[0] | ((USHORT)p[1] << 8));
}

static __inline ULONG RtwLe32(_In_reads_bytes_(4) const UCHAR *p)
{
    return (ULONG)p[0] | ((ULONG)p[1] << 8) | ((ULONG)p[2] << 16) | ((ULONG)p[3] << 24);
}

static __inline VOID RtwPutLe16(_Out_writes_bytes_(2) PUCHAR p, _In_ USHORT v)
{
    p[0] = (UCHAR)(v & 0xFF);
    p[1] = (UCHAR)((v >> 8) & 0xFF);
}

static __inline VOID RtwPutLe32(_Out_writes_bytes_(4) PUCHAR p, _In_ ULONG v)
{
    p[0] = (UCHAR)(v & 0xFF);
    p[1] = (UCHAR)((v >> 8) & 0xFF);
    p[2] = (UCHAR)((v >> 16) & 0xFF);
    p[3] = (UCHAR)((v >> 24) & 0xFF);
}

/* External tables (tables.c) */
extern const ULONG Rtw8821cMacTable[];
extern const ULONG Rtw8821cMacTableCount;
extern const ULONG Rtw8821cAgcTable[];
extern const ULONG Rtw8821cAgcTableCount;
extern const ULONG Rtw8821cAgcBtgType2Table[];
extern const ULONG Rtw8821cAgcBtgType2TableCount;
extern const ULONG Rtw8821cBbTable[];
extern const ULONG Rtw8821cBbTableCount;
extern const ULONG Rtw8821cRfATable[];
extern const ULONG Rtw8821cRfATableCount;
extern const RTW_PWR_SEQ_CMD Rtw8821cPwrDisToEmu[];
extern const RTW_PWR_SEQ_CMD Rtw8821cPwrEmuToAct[];
extern const RTW_PWR_SEQ_CMD Rtw8821cPwrActToEmu[];
extern const RTW_PWR_SEQ_CMD Rtw8821cPwrEmuToDis[];

/* PCIe & MMIO (pci.c) */
UCHAR RtwRead8(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg);
USHORT RtwRead16(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg);
ULONG RtwRead32(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg);
VOID RtwWrite8(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg, _In_ UCHAR Val);
VOID RtwWrite16(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg, _In_ USHORT Val);
VOID RtwWrite32(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg, _In_ ULONG Val);
VOID RtwWrite8Set(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg, _In_ UCHAR Bits);
VOID RtwWrite8Clr(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg, _In_ UCHAR Bits);
VOID RtwWrite32Set(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg, _In_ ULONG Bits);
VOID RtwWrite32Clr(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg, _In_ ULONG Bits);
VOID RtwWrite32Mask(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg, _In_ ULONG Mask, _In_ ULONG Data);
ULONG RtwRead32Mask(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Reg, _In_ ULONG Mask);

NDIS_STATUS RtwPciMapResources(_In_ PRTW_ADAPTER Adapter, _In_ PNDIS_RESOURCE_LIST ResourceList);
NDIS_STATUS RtwPciInitRings(_In_ PRTW_ADAPTER Adapter);
VOID RtwPciSetupHardwareRings(_In_ PRTW_ADAPTER Adapter);
NDIS_STATUS RtwPciRegisterInterrupt(_In_ PRTW_ADAPTER Adapter);
VOID RtwPciEnableInterrupts(_In_ PRTW_ADAPTER Adapter);
VOID RtwPciDisableInterrupts(_In_ PRTW_ADAPTER Adapter);
VOID RtwPciCleanup(_In_ PRTW_ADAPTER Adapter);
NTSTATUS RtwPciSubmitTx(_In_ PRTW_ADAPTER Adapter, _In_ ULONG QueueIdx, _In_reads_bytes_(DescLen) const UCHAR *Desc, _In_ ULONG DescLen, _In_reads_bytes_(PktLen) const UCHAR *Pkt, _In_ ULONG PktLen);
VOID RtwPciReapRx(_In_ PRTW_ADAPTER Adapter);

/* MAC & Efuse (mac.c) */
NTSTATUS RtwMacPowerOn(_In_ PRTW_ADAPTER Adapter);
VOID RtwMacPowerOff(_In_ PRTW_ADAPTER Adapter);
NTSTATUS RtwReadEfuse(_In_ PRTW_ADAPTER Adapter);
NTSTATUS RtwMacInit(_In_ PRTW_ADAPTER Adapter);
VOID RtwSetMacAddress(_In_ PRTW_ADAPTER Adapter, _In_reads_bytes_(6) const UCHAR *Addr);
VOID RtwSetBssid(_In_ PRTW_ADAPTER Adapter, _In_reads_bytes_(6) const UCHAR *Bssid);

/* Firmware (fw.c) */
NTSTATUS RtwLoadFirmware(_In_ PRTW_ADAPTER Adapter);
NTSTATUS RtwDownloadFirmware(_In_ PRTW_ADAPTER Adapter);

/* PHY & RF (phy.c) */
ULONG RtwReadRf(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Addr, _In_ ULONG Mask);
VOID RtwWriteRf(_In_ PRTW_ADAPTER Adapter, _In_ ULONG Addr, _In_ ULONG Mask, _In_ ULONG Data);
NTSTATUS RtwPhyInit(_In_ PRTW_ADAPTER Adapter);
VOID RtwSetChannel(_In_ PRTW_ADAPTER Adapter, _In_ UCHAR Channel, _In_ UCHAR Bandwidth);

/* TX & RX (tx.c, rx.c) */
NTSTATUS RtwTxFrame(_In_ PRTW_ADAPTER Adapter, _In_reads_bytes_(Length) const UCHAR *Frame, _In_ ULONG Length, _In_ BOOLEAN Management);
NTSTATUS RtwSendNetBuffer(_In_ PRTW_ADAPTER Adapter, _In_ PNET_BUFFER NetBuffer, _In_ BOOLEAN Exempt);
VOID RtwHandleRxPacket(_In_ PRTW_ADAPTER Adapter, _In_reads_bytes_(Length) PUCHAR Buffer, _In_ ULONG Length);
VOID NTAPI RtwMiniportReturnNetBufferLists(_In_ NDIS_HANDLE MiniportAdapterContext, _In_ PNET_BUFFER_LIST NetBufferLists, _In_ ULONG ReturnFlags);

/* MLME & OIDs (mlme.c, oid.c) */
ULONG RtwFrameHeaderLength(_In_reads_bytes_(Length) const UCHAR *Frame, _In_ ULONG Length);
ULONG RtwChannelToFrequency(_In_ ULONG Channel);
VOID RtwIndicateDot11Status(_In_ PRTW_ADAPTER Adapter, _In_ NDIS_STATUS StatusCode, _In_reads_bytes_opt_(BufferSize) PVOID Buffer, _In_ ULONG BufferSize);
VOID RtwIndicateLinkState(_In_ PRTW_ADAPTER Adapter, _In_ BOOLEAN Connected);
VOID RtwMlmeReceive(_In_ PRTW_ADAPTER Adapter, _In_reads_bytes_(Length) const UCHAR *Frame, _In_ ULONG Length, _In_ LONG Rssi);
VOID RtwFlushBssTable(_In_ PRTW_ADAPTER Adapter);
ULONG RtwBuildBssList(_In_ PRTW_ADAPTER Adapter, _Out_writes_bytes_opt_(Length) PUCHAR Buffer, _In_ ULONG Length, _Out_ PULONG Needed);
VOID RtwPerformScan(_In_ PRTW_ADAPTER Adapter);
VOID RtwPerformConnect(_In_ PRTW_ADAPTER Adapter);
VOID RtwPerformDisconnect(_In_ PRTW_ADAPTER Adapter);
VOID RtwPerformReset(_In_ PRTW_ADAPTER Adapter);
VOID RtwWakeCommand(_In_ PRTW_ADAPTER Adapter);
VOID RtwTxPump(_In_ PRTW_ADAPTER Adapter);

extern NDIS_OID RtwSupportedOids[];
extern ULONG RtwSupportedOidCount;
NDIS_STATUS NTAPI RtwMiniportOidRequest(_In_ NDIS_HANDLE MiniportAdapterContext, _In_ PNDIS_OID_REQUEST OidRequest);
VOID NTAPI RtwMiniportCancelOidRequest(_In_ NDIS_HANDLE MiniportAdapterContext, _In_ PVOID RequestId);
