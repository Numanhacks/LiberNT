/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     PCIe MMIO register access, TX/RX DMA rings and interrupts
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 *              Copyright (c) 2018-2019 Realtek Corporation (BSD-3-Clause, see COPYING.rtw88)
 */

#include "rtw8821ce.h"

#define NDEBUG
#include <debug.h>

static ULONG
RtwBitShift(
    _In_ ULONG Mask)
{
    ULONG Shift = 0;

    if (!Mask)
        return 0;

    while ((Mask & 1UL) == 0)
    {
        Mask >>= 1;
        Shift++;
    }

    return Shift;
}

UCHAR
RtwRead8(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg)
{
    if (!Adapter->MmioBase || Reg >= Adapter->MmioLength)
        return 0xFF;

    return READ_REGISTER_UCHAR(Adapter->MmioBase + Reg);
}

USHORT
RtwRead16(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg)
{
    if (!Adapter->MmioBase || Reg + 2 > Adapter->MmioLength)
        return 0xFFFF;

    return READ_REGISTER_USHORT((PUSHORT)(Adapter->MmioBase + Reg));
}

ULONG
RtwRead32(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg)
{
    if (!Adapter->MmioBase || Reg + 4 > Adapter->MmioLength)
        return 0xFFFFFFFFUL;

    return READ_REGISTER_ULONG((PULONG)(Adapter->MmioBase + Reg));
}

VOID
RtwWrite8(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ UCHAR Val)
{
    if (!Adapter->MmioBase || Reg >= Adapter->MmioLength)
        return;

    WRITE_REGISTER_UCHAR(Adapter->MmioBase + Reg, Val);
}

VOID
RtwWrite16(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ USHORT Val)
{
    if (!Adapter->MmioBase || Reg + 2 > Adapter->MmioLength)
        return;

    WRITE_REGISTER_USHORT((PUSHORT)(Adapter->MmioBase + Reg), Val);
}

VOID
RtwWrite32(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ ULONG Val)
{
    if (!Adapter->MmioBase || Reg + 4 > Adapter->MmioLength)
        return;

    WRITE_REGISTER_ULONG((PULONG)(Adapter->MmioBase + Reg), Val);
}

VOID
RtwWrite8Set(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ UCHAR Bits)
{
    RtwWrite8(Adapter, Reg, (UCHAR)(RtwRead8(Adapter, Reg) | Bits));
}

VOID
RtwWrite8Clr(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ UCHAR Bits)
{
    RtwWrite8(Adapter, Reg, (UCHAR)(RtwRead8(Adapter, Reg) & ~Bits));
}

VOID
RtwWrite32Set(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ ULONG Bits)
{
    RtwWrite32(Adapter, Reg, RtwRead32(Adapter, Reg) | Bits);
}

VOID
RtwWrite32Clr(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ ULONG Bits)
{
    RtwWrite32(Adapter, Reg, RtwRead32(Adapter, Reg) & ~Bits);
}

VOID
RtwWrite32Mask(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ ULONG Mask,
    _In_ ULONG Data)
{
    ULONG Orig, Shift;

    if (Mask == MASKDWORD)
    {
        RtwWrite32(Adapter, Reg, Data);
        return;
    }

    Shift = RtwBitShift(Mask);
    Orig = RtwRead32(Adapter, Reg);
    Orig = (Orig & ~Mask) | ((Data << Shift) & Mask);
    RtwWrite32(Adapter, Reg, Orig);
}

ULONG
RtwRead32Mask(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Reg,
    _In_ ULONG Mask)
{
    ULONG Val = RtwRead32(Adapter, Reg);

    if (Mask == MASKDWORD)
        return Val;

    return (Val & Mask) >> RtwBitShift(Mask);
}

NDIS_STATUS
RtwPciMapResources(
    _In_ PRTW_ADAPTER Adapter,
    _In_ PNDIS_RESOURCE_LIST ResourceList)
{
    ULONG i;
    PCM_PARTIAL_RESOURCE_DESCRIPTOR Desc;
    NDIS_STATUS Status;
    PVOID Mapped = NULL;

    if (!ResourceList)
        return NDIS_STATUS_RESOURCES;

    for (i = 0; i < ResourceList->Count; i++)
    {
        Desc = &ResourceList->PartialDescriptors[i];
        if (Desc->Type == CmResourceTypeMemory && Desc->u.Memory.Length >= 0x4000)
        {
            Adapter->MmioPhysAddr = Desc->u.Memory.Start;
            Adapter->MmioLength = Desc->u.Memory.Length;
            break;
        }
    }

    if (!Adapter->MmioLength)
    {
        DPRINT1("RTW8821CE: no 16KB+ PCIe BAR memory resource found\n");
        return NDIS_STATUS_RESOURCE_CONFLICT;
    }

    Status = NdisMMapIoSpace(&Mapped,
                             Adapter->MiniportAdapterHandle,
                             Adapter->MmioPhysAddr,
                             Adapter->MmioLength);
    if (Status != NDIS_STATUS_SUCCESS || !Mapped)
    {
        DPRINT1("RTW8821CE: NdisMMapIoSpace failed 0x%08x\n", Status);
        return NDIS_STATUS_RESOURCES;
    }

    Adapter->MmioBase = Mapped;
    DPRINT1("RTW8821CE: mapped PCIe BAR at %p (len 0x%lx)\n", Adapter->MmioBase, Adapter->MmioLength);
    return NDIS_STATUS_SUCCESS;
}

static VOID
NTAPI
RtwDummySgListHandler(
    _In_ PDEVICE_OBJECT DeviceObject,
    _In_ PVOID Reserved,
    _In_ PSCATTER_GATHER_LIST ScatterGatherListBuffer,
    _In_ PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Reserved);
    UNREFERENCED_PARAMETER(ScatterGatherListBuffer);
    UNREFERENCED_PARAMETER(Context);
}

static PVOID
RtwAllocDma32(
    _In_ ULONG Bytes,
    _Out_ PNDIS_PHYSICAL_ADDRESS PhysAddr)
{
    PHYSICAL_ADDRESS Low, High, Boundary;
    PVOID Va;

    Low.QuadPart = 0;
    High.QuadPart = 0xFFFFFFFFULL;
    Boundary.QuadPart = 0;
    Va = MmAllocateContiguousMemorySpecifyCache(Bytes, Low, High, Boundary, MmNonCached);
    if (!Va)
    {
        PhysAddr->QuadPart = 0;
        return NULL;
    }

    RtlZeroMemory(Va, Bytes);
    *PhysAddr = MmGetPhysicalAddress(Va);
    return Va;
}

static NDIS_STATUS
RtwAllocTxRing(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Index,
    _In_ ULONG Len,
    _In_ ULONG DesaReg,
    _In_ ULONG NumReg,
    _In_ ULONG IdxReg)
{
    PRTW_PCI_TX_RING Ring = &Adapter->TxRings[Index];
    ULONG DescBytes = Len * RTW_TX_BUF_DESC_SIZE;
    ULONG i;

    Ring->Len = Len;
    Ring->Wp = 0;
    Ring->Rp = 0;
    Ring->DesaReg = DesaReg;
    Ring->NumReg = NumReg;
    Ring->IdxReg = IdxReg;

    Ring->DescVa = RtwAllocDma32(DescBytes, &Ring->DescPa);
    if (!Ring->DescVa)
        return NDIS_STATUS_RESOURCES;

    for (i = 0; i < Len; i++)
    {
        Ring->SlotVa[i] = RtwAllocDma32(RTW_TX_SLOT_BUF_SIZE, &Ring->SlotPa[i]);
        if (!Ring->SlotVa[i])
            return NDIS_STATUS_RESOURCES;
    }

    return NDIS_STATUS_SUCCESS;
}

NDIS_STATUS
RtwPciInitRings(
    _In_ PRTW_ADAPTER Adapter)
{
    NDIS_SG_DMA_DESCRIPTION DmaDesc;
    NDIS_STATUS Status;
    ULONG i, DescBytes;
    PRTW88_RXBD RxBd;

    RtlZeroMemory(&DmaDesc, sizeof(DmaDesc));
    DmaDesc.Header.Type = NDIS_OBJECT_TYPE_SG_DMA_DESCRIPTION;
    DmaDesc.Header.Revision = NDIS_SG_DMA_DESCRIPTION_REVISION_1;
    DmaDesc.Header.Size = sizeof(DmaDesc);
    DmaDesc.Flags = 0;
    DmaDesc.MaximumPhysicalMapping = RTW_RX_SLOT_BUF_SIZE;
    DmaDesc.ProcessSGListHandler = RtwDummySgListHandler;

    Status = NdisMRegisterScatterGatherDma(Adapter->MiniportAdapterHandle,
                                           &DmaDesc,
                                           &Adapter->DmaHandle);
    if (Status != NDIS_STATUS_SUCCESS)
    {
        DPRINT1("RTW8821CE: NdisMRegisterScatterGatherDma failed 0x%08x\n", Status);
        return Status;
    }

    Status = RtwAllocTxRing(Adapter, RTW_TXQ_BE, RTW_TX_RING_BE_LEN,
                            RTK_PCI_TXBD_DESA_BEQ, RTK_PCI_TXBD_NUM_BEQ, RTK_PCI_TXBD_IDX_BEQ);
    if (Status != NDIS_STATUS_SUCCESS)
        return Status;

    Status = RtwAllocTxRing(Adapter, RTW_TXQ_MGMT, RTW_TX_RING_MGMT_LEN,
                            RTK_PCI_TXBD_DESA_MGMTQ, RTK_PCI_TXBD_NUM_MGMTQ, RTK_PCI_TXBD_IDX_MGMTQ);
    if (Status != NDIS_STATUS_SUCCESS)
        return Status;

    Status = RtwAllocTxRing(Adapter, RTW_TXQ_BCN, RTW_TX_RING_BCN_LEN,
                            RTK_PCI_TXBD_DESA_BCNQ, 0, 0);
    if (Status != NDIS_STATUS_SUCCESS)
        return Status;

    Status = RtwAllocTxRing(Adapter, RTW_TXQ_H2C, RTW_TX_RING_H2C_LEN,
                            RTK_PCI_TXBD_DESA_H2CQ, RTK_PCI_TXBD_NUM_H2CQ, RTK_PCI_TXBD_IDX_H2CQ);
    if (Status != NDIS_STATUS_SUCCESS)
        return Status;

    Adapter->RxRing.Len = RTW_RX_RING_LEN;
    Adapter->RxRing.Rp = 0;
    DescBytes = RTW_RX_RING_LEN * RTW_RX_BUF_DESC_SIZE;

    Adapter->RxRing.DescVa = RtwAllocDma32(DescBytes, &Adapter->RxRing.DescPa);
    if (!Adapter->RxRing.DescVa)
        return NDIS_STATUS_RESOURCES;

    for (i = 0; i < RTW_RX_RING_LEN; i++)
    {
        Adapter->RxRing.SlotVa[i] = RtwAllocDma32(RTW_RX_SLOT_BUF_SIZE, &Adapter->RxRing.SlotPa[i]);
        if (!Adapter->RxRing.SlotVa[i])
            return NDIS_STATUS_RESOURCES;

        RxBd = (PRTW88_RXBD)(Adapter->RxRing.DescVa + i * RTW_RX_BUF_DESC_SIZE);
        RxBd->BufSize = RTW_RX_SLOT_BUF_SIZE;
        RxBd->TotalPktSize = 0;
        RxBd->DmaAddr = Adapter->RxRing.SlotPa[i].LowPart;
    }

    DPRINT1("RTW8821CE: RX ring DescPa=0x%08lx Slot0Pa=0x%08lx\n",
            Adapter->RxRing.DescPa.LowPart, Adapter->RxRing.SlotPa[0].LowPart);
    return NDIS_STATUS_SUCCESS;
}

VOID
RtwPciSetupHardwareRings(
    _In_ PRTW_ADAPTER Adapter)
{
    ULONG i;
    PRTW_PCI_TX_RING Ring;

    RtwWrite8Set(Adapter, RTK_PCI_CTRL + 3, 0xF7);

    for (i = 0; i < RTW_TXQ_COUNT; i++)
    {
        Ring = &Adapter->TxRings[i];
        Ring->Wp = 0;
        Ring->Rp = 0;
        if (Ring->NumReg)
            RtwWrite16(Adapter, Ring->NumReg, (USHORT)(Ring->Len & TRX_BD_IDX_MASK));
        RtwWrite32(Adapter, Ring->DesaReg, Ring->DescPa.LowPart);
    }

    Adapter->RxRing.Rp = 0;
    RtwWrite16(Adapter, RTK_PCI_RXBD_NUM_MPDUQ, (USHORT)(Adapter->RxRing.Len & TRX_BD_IDX_MASK));
    RtwWrite32(Adapter, RTK_PCI_RXBD_DESA_MPDUQ, Adapter->RxRing.DescPa.LowPart);

    RtwWrite32(Adapter, RTK_PCI_TXBD_RWPTR_CLR, 0xFFFFFFFFUL);
    RtwWrite32Set(Adapter, RTK_PCI_TXBD_H2CQ_CSR, BIT_CLR_H2CQ_HOST_IDX | BIT_CLR_H2CQ_HW_IDX);

    RtwWrite32Set(Adapter, RTK_PCI_CTRL, BIT_RST_TRXDMA_INTF | BIT_RX_TAG_EN);
    RtwWrite8Set(Adapter, REG_RXDMA_MODE, BIT_DMA_MODE);
}

static BOOLEAN
NTAPI
RtwPciIsr(
    _In_ NDIS_HANDLE MiniportInterruptContext,
    _Out_ PBOOLEAN QueueDefaultInterruptDpc,
    _Out_ PULONG TargetProcessors)
{
    PRTW_ADAPTER Adapter = MiniportInterruptContext;
    ULONG Hisr0, Hisr1;

    *QueueDefaultInterruptDpc = FALSE;
    *TargetProcessors = 0;

    if (!Adapter->IrqEnabled || Adapter->Halting)
        return FALSE;

    Hisr0 = RtwRead32(Adapter, RTK_PCI_HISR0);
    Hisr1 = RtwRead32(Adapter, RTK_PCI_HISR1);
    if (Hisr0 == 0xFFFFFFFFUL)
        return FALSE;

    if ((Hisr0 & Adapter->IrqMask0) == 0 && (Hisr1 & Adapter->IrqMask1) == 0)
        return FALSE;

    RtwWrite32(Adapter, RTK_PCI_HIMR0, 0);
    RtwWrite32(Adapter, RTK_PCI_HIMR1, 0);
    RtwWrite32(Adapter, RTK_PCI_HISR0, Hisr0);
    RtwWrite32(Adapter, RTK_PCI_HISR1, Hisr1);

    *QueueDefaultInterruptDpc = TRUE;
    return TRUE;
}

static VOID
NTAPI
RtwPciDpc(
    _In_ NDIS_HANDLE MiniportInterruptContext,
    _In_ PVOID MiniportDpcContext,
    _In_ PVOID ReceiveThrottleParameters,
    _In_ PVOID NdisReserved2)
{
    PRTW_ADAPTER Adapter = MiniportInterruptContext;

    UNREFERENCED_PARAMETER(MiniportDpcContext);
    UNREFERENCED_PARAMETER(ReceiveThrottleParameters);
    UNREFERENCED_PARAMETER(NdisReserved2);

    if (Adapter->Halting)
        return;

    KeSetEvent(&Adapter->WorkerEvent, IO_NETWORK_INCREMENT, FALSE);

    if (Adapter->IrqEnabled)
    {
        RtwWrite32(Adapter, RTK_PCI_HIMR0, Adapter->IrqMask0);
        RtwWrite32(Adapter, RTK_PCI_HIMR1, Adapter->IrqMask1);
    }
}

static VOID
NTAPI
RtwPciDisableIsr(
    _In_ NDIS_HANDLE MiniportInterruptContext)
{
    PRTW_ADAPTER Adapter = MiniportInterruptContext;

    RtwWrite32(Adapter, RTK_PCI_HIMR0, 0);
    RtwWrite32(Adapter, RTK_PCI_HIMR1, 0);
}

static VOID
NTAPI
RtwPciEnableIsr(
    _In_ NDIS_HANDLE MiniportInterruptContext)
{
    PRTW_ADAPTER Adapter = MiniportInterruptContext;

    if (Adapter->IrqEnabled)
    {
        RtwWrite32(Adapter, RTK_PCI_HIMR0, Adapter->IrqMask0);
        RtwWrite32(Adapter, RTK_PCI_HIMR1, Adapter->IrqMask1);
    }
}

NDIS_STATUS
RtwPciRegisterInterrupt(
    _In_ PRTW_ADAPTER Adapter)
{
    NDIS_MINIPORT_INTERRUPT_CHARACTERISTICS IntChars;
    NDIS_STATUS Status;

    Adapter->IrqMask0 = IMR_ROK | IMR_RDU | IMR_BEDOK | IMR_MGNTDOK | IMR_C2HCMD | IMR_HISR1_IND_INT;
    Adapter->IrqMask1 = IMR_RXFOVW | IMR_TXFOVW;

    RtlZeroMemory(&IntChars, sizeof(IntChars));
    IntChars.Header.Type = NDIS_OBJECT_TYPE_MINIPORT_INTERRUPT;
    IntChars.Header.Revision = NDIS_MINIPORT_INTERRUPT_REVISION_1;
    IntChars.Header.Size = sizeof(IntChars);
    IntChars.InterruptHandler = RtwPciIsr;
    IntChars.InterruptDpcHandler = RtwPciDpc;
    IntChars.DisableInterruptHandler = RtwPciDisableIsr;
    IntChars.EnableInterruptHandler = RtwPciEnableIsr;

    Status = NdisMRegisterInterruptEx(Adapter->MiniportAdapterHandle,
                                      Adapter,
                                      &IntChars,
                                      &Adapter->InterruptHandle);
    if (Status == NDIS_STATUS_SUCCESS)
        Adapter->InterruptRegistered = TRUE;
    else
        DPRINT1("RTW8821CE: NdisMRegisterInterruptEx failed 0x%08x\n", Status);

    return Status;
}

VOID
RtwPciEnableInterrupts(
    _In_ PRTW_ADAPTER Adapter)
{
    Adapter->IrqEnabled = TRUE;
    RtwWrite32(Adapter, RTK_PCI_HISR0, 0xFFFFFFFFUL);
    RtwWrite32(Adapter, RTK_PCI_HISR1, 0xFFFFFFFFUL);
    RtwWrite32(Adapter, RTK_PCI_HIMR0, Adapter->IrqMask0);
    RtwWrite32(Adapter, RTK_PCI_HIMR1, Adapter->IrqMask1);
}

VOID
RtwPciDisableInterrupts(
    _In_ PRTW_ADAPTER Adapter)
{
    Adapter->IrqEnabled = FALSE;
    RtwWrite32(Adapter, RTK_PCI_HIMR0, 0);
    RtwWrite32(Adapter, RTK_PCI_HIMR1, 0);
}

NTSTATUS
RtwPciSubmitTx(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG QueueIdx,
    _In_reads_bytes_(DescLen) const UCHAR *Desc,
    _In_ ULONG DescLen,
    _In_reads_bytes_(PktLen) const UCHAR *Pkt,
    _In_ ULONG PktLen)
{
    PRTW_PCI_TX_RING Ring;
    PRTW88_TXBD TxBd;
    PUCHAR SlotVa;
    ULONG SlotPa, TotalLen, PsbLen, NextWp, HwRp;
    ULONG Poll;

    if (QueueIdx >= RTW_TXQ_COUNT || DescLen + PktLen > RTW_TX_SLOT_BUF_SIZE)
        return STATUS_INVALID_PARAMETER;

    Ring = &Adapter->TxRings[QueueIdx];
    TotalLen = DescLen + PktLen;
    PsbLen = (TotalLen - 1) / 128 + 1;

    if (QueueIdx == RTW_TXQ_BCN)
    {
        Ring->Wp = 0;
        SlotVa = Ring->SlotVa[0];
        SlotPa = Ring->SlotPa[0].LowPart;
        RtlCopyMemory(SlotVa, Desc, DescLen);
        if (PktLen)
            RtlCopyMemory(SlotVa + DescLen, Pkt, PktLen);

        TxBd = (PRTW88_TXBD)Ring->DescVa;
        RtlZeroMemory(TxBd, sizeof(*TxBd));
        TxBd->Seg[0].PsbLen = (USHORT)(PsbLen | (1U << RTK_PCI_TXBD_OWN_OFFSET));
        TxBd->Seg[0].BufSize = (USHORT)DescLen;
        TxBd->Seg[0].DmaAddr = SlotPa;
        TxBd->Seg[1].BufSize = (USHORT)PktLen;
        TxBd->Seg[1].DmaAddr = SlotPa + DescLen;

        KeMemoryBarrier();
        RtwWrite8Set(Adapter, RTK_PCI_TXBD_BCN_WORK, BIT_PCI_BCNQ_FLAG);
        KeStallExecutionProcessor(200);
        return STATUS_SUCCESS;
    }

    NextWp = (Ring->Wp + 1) % Ring->Len;
    for (Poll = 0; Poll < 500; Poll++)
    {
        HwRp = (RtwRead16(Adapter, Ring->IdxReg + 2)) & TRX_BD_IDX_MASK;
        Ring->Rp = HwRp;
        if (NextWp != HwRp)
            break;
        KeStallExecutionProcessor(20);
    }
    if (NextWp == Ring->Rp)
        return STATUS_DEVICE_BUSY;

    SlotVa = Ring->SlotVa[Ring->Wp];
    SlotPa = Ring->SlotPa[Ring->Wp].LowPart;
    RtlCopyMemory(SlotVa, Desc, DescLen);
    if (PktLen)
        RtlCopyMemory(SlotVa + DescLen, Pkt, PktLen);

    TxBd = (PRTW88_TXBD)(Ring->DescVa + Ring->Wp * RTW_TX_BUF_DESC_SIZE);
    RtlZeroMemory(TxBd, sizeof(*TxBd));
    TxBd->Seg[0].PsbLen = (USHORT)PsbLen;
    TxBd->Seg[0].BufSize = (USHORT)DescLen;
    TxBd->Seg[0].DmaAddr = SlotPa;
    TxBd->Seg[1].BufSize = (USHORT)PktLen;
    TxBd->Seg[1].DmaAddr = SlotPa + DescLen;

    KeMemoryBarrier();
    Ring->Wp = NextWp;
    RtwWrite16(Adapter, Ring->IdxReg, (USHORT)(Ring->Wp & TRX_BD_IDX_MASK));
    return STATUS_SUCCESS;
}

VOID
RtwPciReapRx(
    _In_ PRTW_ADAPTER Adapter)
{
    PRTW_PCI_RX_RING Ring = &Adapter->RxRing;
    ULONG HwWp, Count = 0;
    PRTW88_RXBD RxBd;
    PUCHAR SlotVa;
    ULONG SlotPa;

    if (!Ring->DescVa || !Adapter->PowerOn)
        return;

    ExAcquireFastMutex(&Adapter->RxLock);

    HwWp = (RtwRead32(Adapter, RTK_PCI_RXBD_IDX_MPDUQ) >> 16) & TRX_BD_IDX_MASK;
    while (Ring->Rp != HwWp && Count < Ring->Len)
    {
        SlotVa = Ring->SlotVa[Ring->Rp];
        SlotPa = Ring->SlotPa[Ring->Rp].LowPart;

        KeMemoryBarrier();
        RtwHandleRxPacket(Adapter, SlotVa, RTW_RX_SLOT_BUF_SIZE);

        RxBd = (PRTW88_RXBD)(Ring->DescVa + Ring->Rp * RTW_RX_BUF_DESC_SIZE);
        RxBd->BufSize = RTW_RX_SLOT_BUF_SIZE;
        RxBd->TotalPktSize = 0;
        RxBd->DmaAddr = SlotPa;

        Ring->Rp = (Ring->Rp + 1) % Ring->Len;
        Count++;
    }

    if (Count > 0)
    {
        KeMemoryBarrier();
        RtwWrite16(Adapter, RTK_PCI_RXBD_IDX_MPDUQ, (USHORT)(Ring->Rp & TRX_BD_IDX_MASK));
    }

    ExReleaseFastMutex(&Adapter->RxLock);
}

VOID
RtwPciCleanup(
    _In_ PRTW_ADAPTER Adapter)
{
    ULONG i, j;

    if (Adapter->InterruptRegistered)
    {
        RtwPciDisableInterrupts(Adapter);
        NdisMDeregisterInterruptEx(Adapter->InterruptHandle);
        Adapter->InterruptRegistered = FALSE;
    }

    for (i = 0; i < RTW_TXQ_COUNT; i++)
    {
        if (Adapter->TxRings[i].DescVa)
        {
            MmFreeContiguousMemory(Adapter->TxRings[i].DescVa);
            Adapter->TxRings[i].DescVa = NULL;
        }
        for (j = 0; j < Adapter->TxRings[i].Len; j++)
        {
            if (Adapter->TxRings[i].SlotVa[j])
            {
                MmFreeContiguousMemory(Adapter->TxRings[i].SlotVa[j]);
                Adapter->TxRings[i].SlotVa[j] = NULL;
            }
        }
    }

    if (Adapter->RxRing.DescVa)
    {
        MmFreeContiguousMemory(Adapter->RxRing.DescVa);
        Adapter->RxRing.DescVa = NULL;
    }
    for (j = 0; j < Adapter->RxRing.Len; j++)
    {
        if (Adapter->RxRing.SlotVa[j])
        {
            MmFreeContiguousMemory(Adapter->RxRing.SlotVa[j]);
            Adapter->RxRing.SlotVa[j] = NULL;
        }
    }

    if (Adapter->DmaHandle)
    {
        NdisMDeregisterScatterGatherDma(Adapter->DmaHandle);
        Adapter->DmaHandle = NULL;
    }

    if (Adapter->MmioBase)
    {
        NdisMUnmapIoSpace(Adapter->MiniportAdapterHandle,
                          Adapter->MmioBase,
                          Adapter->MmioLength);
        Adapter->MmioBase = NULL;
    }
}
