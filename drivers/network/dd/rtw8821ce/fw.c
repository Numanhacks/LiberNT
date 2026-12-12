/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     RTL8821C firmware file loading and WCPU IDDMA download
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 *              Copyright (c) 2018-2019 Realtek Corporation (BSD-3-Clause, see COPYING.rtw88)
 */

#include "rtw8821ce.h"

#define NDEBUG
#include <debug.h>

#define RTW_FW_CHUNK_MAX                0x0F00UL
#define RTW_FW_POLL_COUNT               2000

static BOOLEAN
RtwWaitHwReady32(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ ULONG Mask,
    _In_ ULONG Target)
{
    ULONG i;

    for (i = 0; i < RTW_FW_POLL_COUNT; i++)
    {
        if ((RtwRead32(Adapter, Reg) & Mask) == Target)
            return TRUE;
        KeStallExecutionProcessor(50);
    }

    return FALSE;
}

static VOID
RtwWlanCpuEnable(
    _In_ PRTW_ADAPTER Adapter,
    _In_ BOOLEAN Enable)
{
    if (Enable)
    {
        RtwWrite8Set(Adapter, REG_RSV_CTRL + 1, BIT_WLMCU_IOIF);
        RtwWrite8Set(Adapter, REG_SYS_FUNC_EN + 1, BIT_FEN_CPUEN);
    }
    else
    {
        RtwWrite8Clr(Adapter, REG_SYS_FUNC_EN + 1, BIT_FEN_CPUEN);
        RtwWrite8Clr(Adapter, REG_RSV_CTRL + 1, BIT_WLMCU_IOIF);
    }
}

static VOID
RtwFillTxDescChecksum(
    _Inout_updates_bytes_(RTW_TX_PKT_DESC_SIZE) PUCHAR Desc)
{
    USHORT Sum = 0;
    const USHORT *Words = (const USHORT *)Desc;
    ULONG i;
    PRTW88_TX_DESC TxDesc = (PRTW88_TX_DESC)Desc;

    TxDesc->W7 &= ~0xFFFFUL;
    for (i = 0; i < 16; i++)
        Sum ^= Words[i];
    TxDesc->W7 |= Sum;
}

static NTSTATUS
RtwSendFwRsvdPage(
    _In_ PRTW_ADAPTER Adapter,
    _In_ USHORT PageAddr,
    _In_reads_bytes_(Size) const UCHAR *Data,
    _In_ ULONG Size)
{
    RTW88_TX_DESC Desc;
    UCHAR BcnCtrl;
    NTSTATUS Status;
    ULONG i;

    RtwWrite16(Adapter, REG_FIFOPAGE_CTRL_2, PageAddr | BIT_BCN_VALID_V1);

    BcnCtrl = RtwRead8(Adapter, REG_BCN_CTRL);
    RtwWrite8(Adapter, REG_BCN_CTRL, (UCHAR)((BcnCtrl & ~BIT_EN_BCN_FUNCTION) | BIT_DIS_TSF_UDT));

    RtlZeroMemory(&Desc, sizeof(Desc));
    Desc.W0 = (Size & 0xFFFFUL) | ((ULONG)RTW_TX_PKT_DESC_SIZE << 16) | RTW_BIT(26) | RTW_BIT(31);
    Desc.W1 = ((ULONG)RTW_QSEL_BEACON << 8);
    Desc.W3 = RTW_BIT(8) | RTW_BIT(10);
    RtwFillTxDescChecksum((PUCHAR)&Desc);

    Status = RtwPciSubmitTx(Adapter, RTW_TXQ_BCN, (const UCHAR *)&Desc, sizeof(Desc), Data, Size);
    if (!NT_SUCCESS(Status))
        return Status;

    for (i = 0; i < 200; i++)
    {
        if (RtwRead16(Adapter, REG_FIFOPAGE_CTRL_2) & BIT_BCN_VALID_V1)
            return STATUS_SUCCESS;
        KeStallExecutionProcessor(50);
    }

    return STATUS_SUCCESS;
}

static NTSTATUS
RtwIddmaCopy(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Src,
    _In_ ULONG Dst,
    _In_ ULONG Len,
    _In_ BOOLEAN First)
{
    ULONG Ctrl = BIT_DDMACH0_CHKSUM_EN | BIT_DDMACH0_OWN | (Len & BIT_MASK_DDMACH0_DLEN);

    if (!RtwWaitHwReady32(Adapter, REG_DDMA_CH0CTRL, BIT_DDMACH0_OWN, 0))
        return STATUS_IO_TIMEOUT;

    if (!First)
        Ctrl |= BIT_DDMACH0_CHKSUM_CONT;

    RtwWrite32(Adapter, REG_DDMA_CH0SA, Src);
    RtwWrite32(Adapter, REG_DDMA_CH0DA, Dst);
    RtwWrite32(Adapter, REG_DDMA_CH0CTRL, Ctrl);

    if (!RtwWaitHwReady32(Adapter, REG_DDMA_CH0CTRL, BIT_DDMACH0_OWN, 0))
        return STATUS_IO_TIMEOUT;

    return STATUS_SUCCESS;
}

static NTSTATUS
RtwDownloadFwRegion(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_bytes_(Size) const UCHAR *Data,
    _In_ ULONG Dst,
    _In_ ULONG Size)
{
    ULONG Offset = 0, Chunk;
    BOOLEAN First = TRUE;
    UCHAR FwCtrl;
    NTSTATUS Status;

    RtwWrite32Set(Adapter, REG_DDMA_CH0CTRL, BIT_DDMACH0_RESET_CHKSUM_STS);

    while (Offset < Size)
    {
        Chunk = (Size - Offset >= RTW_FW_CHUNK_MAX) ? RTW_FW_CHUNK_MAX : (Size - Offset);
        Status = RtwSendFwRsvdPage(Adapter, 0, Data + Offset, Chunk);
        if (!NT_SUCCESS(Status))
            return Status;

        Status = RtwIddmaCopy(Adapter,
                              OCPBASE_TXBUF_88XX + RTW_TX_PKT_DESC_SIZE,
                              Dst + Offset,
                              Chunk,
                              First);
        if (!NT_SUCCESS(Status))
            return Status;

        First = FALSE;
        Offset += Chunk;
    }

    FwCtrl = RtwRead8(Adapter, REG_MCUFW_CTRL);
    if (RtwRead32(Adapter, REG_DDMA_CH0CTRL) & BIT_DDMACH0_CHKSUM_STS)
    {
        if (Dst < OCPBASE_DMEM_88XX)
            FwCtrl = (UCHAR)((FwCtrl | BIT_IMEM_DW_OK) & ~BIT_IMEM_CHKSUM_OK);
        else
            FwCtrl = (UCHAR)((FwCtrl | BIT_DMEM_DW_OK) & ~BIT_DMEM_CHKSUM_OK);
        RtwWrite8(Adapter, REG_MCUFW_CTRL, FwCtrl);
        DPRINT1("RTW8821CE: firmware checksum mismatch for dst 0x%08lx\n", Dst);
        return STATUS_DATA_ERROR;
    }

    if (Dst < OCPBASE_DMEM_88XX)
        FwCtrl |= (BIT_IMEM_DW_OK | BIT_IMEM_CHKSUM_OK);
    else
        FwCtrl |= (BIT_DMEM_DW_OK | BIT_DMEM_CHKSUM_OK);
    RtwWrite8(Adapter, REG_MCUFW_CTRL, FwCtrl);

    return STATUS_SUCCESS;
}

NTSTATUS
RtwLoadFirmware(
    _In_ PRTW_ADAPTER Adapter)
{
    FILE_STANDARD_INFORMATION FileInfo;
    OBJECT_ATTRIBUTES Attributes;
    IO_STATUS_BLOCK IoStatus;
    UNICODE_STRING Path;
    HANDLE Handle;
    NTSTATUS Status;
    PUCHAR Buffer;
    ULONG Length;

    if (Adapter->Firmware)
        return STATUS_SUCCESS;

    RtlInitUnicodeString(&Path, RTW_FIRMWARE_PATH);
    InitializeObjectAttributes(&Attributes, &Path, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, NULL, NULL);
    Status = ZwCreateFile(&Handle,
                          GENERIC_READ | SYNCHRONIZE,
                          &Attributes,
                          &IoStatus,
                          NULL,
                          FILE_ATTRIBUTE_NORMAL,
                          FILE_SHARE_READ,
                          FILE_OPEN,
                          FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE,
                          NULL,
                          0);
    if (!NT_SUCCESS(Status))
    {
        DPRINT1("RTW8821CE: firmware %ws unavailable 0x%08lx\n", RTW_FIRMWARE_PATH, Status);
        return Status;
    }

    Status = ZwQueryInformationFile(Handle, &IoStatus, &FileInfo, sizeof(FileInfo), FileStandardInformation);
    if (!NT_SUCCESS(Status) ||
        FileInfo.EndOfFile.QuadPart <= RTW_FW_HDR_SIZE ||
        FileInfo.EndOfFile.QuadPart > RTW_FIRMWARE_MAX_SIZE)
    {
        ZwClose(Handle);
        return NT_SUCCESS(Status) ? STATUS_INVALID_IMAGE_FORMAT : Status;
    }

    Length = (ULONG)FileInfo.EndOfFile.QuadPart;
    Buffer = ExAllocatePoolWithTag(PagedPool, Length, RTW_TAG);
    if (!Buffer)
    {
        ZwClose(Handle);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    Status = ZwReadFile(Handle, NULL, NULL, NULL, &IoStatus, Buffer, Length, NULL, NULL);
    ZwClose(Handle);
    if (!NT_SUCCESS(Status) || IoStatus.Information != Length)
    {
        ExFreePoolWithTag(Buffer, RTW_TAG);
        return NT_SUCCESS(Status) ? STATUS_END_OF_FILE : Status;
    }

    Adapter->Firmware = Buffer;
    Adapter->FirmwareLength = Length;
    return STATUS_SUCCESS;
}

NTSTATUS
RtwDownloadFirmware(
    _In_ PRTW_ADAPTER Adapter)
{
    const RTW88_FW_HDR *Hdr;
    ULONG DmemSize, ImemSize, EmemSize, ExpectedSize;
    ULONG DmemAddr, ImemAddr, EmemAddr;
    UCHAR SavedPqMap, SavedCr, SavedBcnCtrl;
    USHORT SavedFifoPg1, FwCtrl16;
    ULONG SavedRqpn2;
    const UCHAR *Cursor;
    NTSTATUS Status;

    if (!Adapter->Firmware || Adapter->FirmwareLength <= RTW_FW_HDR_SIZE)
        return STATUS_INVALID_IMAGE_FORMAT;

    Hdr = (const RTW88_FW_HDR *)Adapter->Firmware;
    if (Hdr->Signature != RTW_FW_SIGNATURE_8821C)
    {
        DPRINT1("RTW8821CE: unexpected firmware signature 0x%04x\n", Hdr->Signature);
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    DmemSize = Hdr->DmemSize + RTW_FW_HDR_CHKSUM_SIZE;
    ImemSize = Hdr->ImemSize + RTW_FW_HDR_CHKSUM_SIZE;
    EmemSize = (Hdr->MemUsage & RTW_BIT(4)) ? (Hdr->EmemSize + RTW_FW_HDR_CHKSUM_SIZE) : 0;
    ExpectedSize = RTW_FW_HDR_SIZE + DmemSize + ImemSize + EmemSize;
    if (ExpectedSize != Adapter->FirmwareLength)
    {
        DPRINT1("RTW8821CE: firmware size mismatch expected=%lu actual=%lu\n", ExpectedSize, Adapter->FirmwareLength);
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    RtwWlanCpuEnable(Adapter, FALSE);

    SavedPqMap = RtwRead8(Adapter, REG_TXDMA_PQ_MAP + 1);
    SavedCr = RtwRead8(Adapter, REG_CR);
    SavedFifoPg1 = RtwRead16(Adapter, REG_FIFOPAGE_INFO_1);
    SavedRqpn2 = RtwRead32(Adapter, REG_RQPN_CTRL_2) | BIT_LD_RQPN;
    SavedBcnCtrl = RtwRead8(Adapter, REG_BCN_CTRL);

    RtwWrite8(Adapter, REG_TXDMA_PQ_MAP + 1, (UCHAR)(RTW_DMA_MAPPING_HIGH << 6));
    RtwWrite8(Adapter, REG_CR, BIT_HCI_TXDMA_EN | BIT_TXDMA_EN);
    RtwWrite32(Adapter, REG_H2CQ_CSR, BIT_H2CQ_FULL);
    RtwWrite16(Adapter, REG_FIFOPAGE_INFO_1, 0x200);
    RtwWrite32(Adapter, REG_RQPN_CTRL_2, SavedRqpn2);
    RtwWrite8(Adapter, REG_BCN_CTRL, (UCHAR)((SavedBcnCtrl & ~BIT_EN_BCN_FUNCTION) | BIT_DIS_TSF_UDT));

    RtwWrite8Clr(Adapter, REG_CPU_DMEM_CON + 2, (UCHAR)(BIT_WL_PLATFORM_RST >> 16));
    RtwWrite8Clr(Adapter, REG_SYS_CLK_CTRL + 1, (UCHAR)(BIT_CPU_CLK_EN >> 8));
    RtwWrite8Set(Adapter, REG_CPU_DMEM_CON + 2, (UCHAR)(BIT_WL_PLATFORM_RST >> 16));
    RtwWrite8Set(Adapter, REG_SYS_CLK_CTRL + 1, (UCHAR)(BIT_CPU_CLK_EN >> 8));

    FwCtrl16 = (USHORT)((RtwRead16(Adapter, REG_MCUFW_CTRL) & 0x3800) | BIT_MCUFWDL_EN);
    RtwWrite16(Adapter, REG_MCUFW_CTRL, FwCtrl16);

    Cursor = Adapter->Firmware + RTW_FW_HDR_SIZE;
    DmemAddr = Hdr->DmemAddr & ~RTW_BIT(31);
    Status = RtwDownloadFwRegion(Adapter, Cursor, DmemAddr, DmemSize);
    if (!NT_SUCCESS(Status))
        goto Fail;

    Cursor += DmemSize;
    ImemAddr = Hdr->ImemAddr & ~RTW_BIT(31);
    Status = RtwDownloadFwRegion(Adapter, Cursor, ImemAddr, ImemSize);
    if (!NT_SUCCESS(Status))
        goto Fail;

    if (EmemSize)
    {
        Cursor += ImemSize;
        EmemAddr = Hdr->EmemAddr & ~RTW_BIT(31);
        Status = RtwDownloadFwRegion(Adapter, Cursor, EmemAddr, EmemSize);
        if (!NT_SUCCESS(Status))
            goto Fail;
    }

    RtwWrite8(Adapter, REG_TXDMA_PQ_MAP + 1, SavedPqMap);
    RtwWrite8(Adapter, REG_CR, SavedCr);
    RtwWrite32(Adapter, REG_H2CQ_CSR, BIT_H2CQ_FULL);
    RtwWrite16(Adapter, REG_FIFOPAGE_INFO_1, SavedFifoPg1);
    RtwWrite32(Adapter, REG_RQPN_CTRL_2, SavedRqpn2);
    RtwWrite8(Adapter, REG_BCN_CTRL, SavedBcnCtrl);

    RtwWrite32(Adapter, REG_TXDMA_STATUS, BTI_PAGE_OVF);
    FwCtrl16 = RtwRead16(Adapter, REG_MCUFW_CTRL);
    if ((FwCtrl16 & BIT_CHECK_SUM_OK) == BIT_CHECK_SUM_OK)
    {
        FwCtrl16 = (USHORT)((FwCtrl16 | BIT_FW_DW_RDY) & ~BIT_MCUFWDL_EN);
        RtwWrite16(Adapter, REG_MCUFW_CTRL, FwCtrl16);
    }

    RtwWlanCpuEnable(Adapter, TRUE);

    if (!RtwWaitHwReady32(Adapter, REG_MCUFW_CTRL, FW_READY_MASK, FW_READY))
    {
        DPRINT1("RTW8821CE: firmware failed to reach FW_READY (0x%04x)\n",
                RtwRead16(Adapter, REG_MCUFW_CTRL));
        Status = STATUS_IO_TIMEOUT;
        goto Fail;
    }

    RtwPciSetupHardwareRings(Adapter);
    Adapter->FirmwareRunning = TRUE;
    DPRINT1("RTW8821CE: firmware v%u.%u running\n", Hdr->Version, Hdr->Subversion);
    return STATUS_SUCCESS;

Fail:
    RtwWrite8Clr(Adapter, REG_MCUFW_CTRL, BIT_MCUFWDL_EN);
    RtwWrite8Set(Adapter, REG_SYS_FUNC_EN + 1, BIT_FEN_CPUEN);
    return Status;
}
