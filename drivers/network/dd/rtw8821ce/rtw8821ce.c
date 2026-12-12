/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     Driver entry, miniport lifecycle, worker and command threads
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 */

#include "rtw8821ce.h"

#define NDEBUG
#include <debug.h>

static NDIS_HANDLE RtwMiniportDriverHandle;

VOID
RtwWakeCommand(
    _In_ PRTW_ADAPTER Adapter)
{
    KeSetEvent(&Adapter->CommandEvent, IO_NETWORK_INCREMENT, FALSE);
}

static VOID
RtwCompleteNbls(
    _In_ PRTW_ADAPTER Adapter,
    _In_opt_ PNET_BUFFER_LIST Nbls,
    _In_ NDIS_STATUS Status,
    _In_ BOOLEAN AtDispatch)
{
    PNET_BUFFER_LIST Nbl;

    if (!Nbls)
        return;

    for (Nbl = Nbls; Nbl; Nbl = NET_BUFFER_LIST_NEXT_NBL(Nbl))
        NET_BUFFER_LIST_STATUS(Nbl) = Status;

    NdisMSendNetBufferListsComplete(Adapter->MiniportAdapterHandle,
                                    Nbls,
                                    AtDispatch ? NDIS_SEND_COMPLETE_FLAGS_DISPATCH_LEVEL : 0);
}

static PNET_BUFFER_LIST
RtwDequeueNbl(
    _In_ PRTW_ADAPTER Adapter)
{
    PNET_BUFFER_LIST Nbl;

    NdisAcquireSpinLock(&Adapter->TxQueueLock);
    Nbl = Adapter->TxQueueHead;
    if (Nbl)
    {
        Adapter->TxQueueHead = NET_BUFFER_LIST_NEXT_NBL(Nbl);
        if (!Adapter->TxQueueHead)
            Adapter->TxQueueTail = NULL;
        NET_BUFFER_LIST_NEXT_NBL(Nbl) = NULL;
    }
    NdisReleaseSpinLock(&Adapter->TxQueueLock);

    return Nbl;
}

VOID
RtwTxPump(
    _In_ PRTW_ADAPTER Adapter)
{
    PDOT11_EXTSTA_SEND_CONTEXT SendContext;
    PNET_BUFFER_LIST Nbl;
    PNET_BUFFER NetBuffer;
    NDIS_STATUS Status;
    BOOLEAN Exempt;

    while ((Nbl = RtwDequeueNbl(Adapter)) != NULL)
    {
        Status = NDIS_STATUS_SUCCESS;
        if (Adapter->LinkState != RtwLinkAssociated || !Adapter->DataPathRunning || Adapter->Halting)
        {
            Status = NDIS_STATUS_MEDIA_DISCONNECTED;
        }
        else
        {
            SendContext = NET_BUFFER_LIST_INFO(Nbl, MediaSpecificInformation);
            Exempt = SendContext && SendContext->usExemptionActionType == DOT11_EXEMPT_ALWAYS;

            for (NetBuffer = NET_BUFFER_LIST_FIRST_NB(Nbl); NetBuffer; NetBuffer = NET_BUFFER_NEXT_NB(NetBuffer))
            {
                if (NT_SUCCESS(RtwSendNetBuffer(Adapter, NetBuffer, Exempt)))
                {
                    Adapter->TxOk++;
                }
                else
                {
                    Adapter->TxError++;
                    Status = NDIS_STATUS_FAILURE;
                }
            }
        }

        RtwCompleteNbls(Adapter, Nbl, Status, FALSE);
        InterlockedDecrement(&Adapter->TxPending);
    }
}

static VOID
NTAPI
RtwWorkerThread(
    _In_ PVOID Context)
{
    PRTW_ADAPTER Adapter = Context;
    LARGE_INTEGER Timeout;

    Timeout.QuadPart = -100000LL;
    while (!Adapter->WorkerStop)
    {
        KeWaitForSingleObject(&Adapter->WorkerEvent, Executive, KernelMode, FALSE, &Timeout);
        if (Adapter->WorkerStop)
            break;

        RtwPciReapRx(Adapter);
        RtwTxPump(Adapter);
    }

    KeSetEvent(&Adapter->WorkerStopped, IO_NO_INCREMENT, FALSE);
    PsTerminateSystemThread(STATUS_SUCCESS);
}

static VOID
NTAPI
RtwCommandThread(
    _In_ PVOID Context)
{
    PRTW_ADAPTER Adapter = Context;
    BOOLEAN DoScan, DoConnect, DoDisconnect, DoReset;

    while (!Adapter->CommandStop)
    {
        KeWaitForSingleObject(&Adapter->CommandEvent, Executive, KernelMode, FALSE, NULL);
        if (Adapter->CommandStop)
            break;

        NdisAcquireSpinLock(&Adapter->Lock);
        DoReset = Adapter->ResetPending;
        Adapter->ResetPending = FALSE;
        DoDisconnect = Adapter->DisconnectPending;
        Adapter->DisconnectPending = FALSE;
        DoScan = Adapter->ScanPending;
        Adapter->ScanPending = FALSE;
        DoConnect = Adapter->ConnectPending;
        Adapter->ConnectPending = FALSE;
        NdisReleaseSpinLock(&Adapter->Lock);

        if (DoReset)
            RtwPerformReset(Adapter);
        if (DoDisconnect)
            RtwPerformDisconnect(Adapter);
        if (DoScan)
            RtwPerformScan(Adapter);
        if (DoConnect)
            RtwPerformConnect(Adapter);
    }

    KeSetEvent(&Adapter->CommandStopped, IO_NO_INCREMENT, FALSE);
    PsTerminateSystemThread(STATUS_SUCCESS);
}

static VOID
NTAPI
RtwMiniportSendNetBufferLists(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ PNET_BUFFER_LIST NetBufferLists,
    _In_ NDIS_PORT_NUMBER PortNumber,
    _In_ ULONG SendFlags)
{
    PRTW_ADAPTER Adapter = MiniportAdapterContext;
    BOOLEAN AtDispatch = NDIS_TEST_SEND_AT_DISPATCH_LEVEL(SendFlags) ? TRUE : FALSE;
    PNET_BUFFER_LIST Tail;
    LONG Count = 1;

    UNREFERENCED_PARAMETER(PortNumber);

    if (!Adapter->DataPathRunning || Adapter->Halting)
    {
        RtwCompleteNbls(Adapter, NetBufferLists, NDIS_STATUS_PAUSED, AtDispatch);
        return;
    }

    if (Adapter->LinkState != RtwLinkAssociated)
    {
        RtwCompleteNbls(Adapter, NetBufferLists, NDIS_STATUS_MEDIA_DISCONNECTED, AtDispatch);
        return;
    }

    for (Tail = NetBufferLists; NET_BUFFER_LIST_NEXT_NBL(Tail); Tail = NET_BUFFER_LIST_NEXT_NBL(Tail))
        Count++;

    InterlockedExchangeAdd(&Adapter->TxPending, Count);
    NdisAcquireSpinLock(&Adapter->TxQueueLock);
    if (Adapter->TxQueueTail)
        NET_BUFFER_LIST_NEXT_NBL(Adapter->TxQueueTail) = NetBufferLists;
    else
        Adapter->TxQueueHead = NetBufferLists;
    Adapter->TxQueueTail = Tail;
    NdisReleaseSpinLock(&Adapter->TxQueueLock);

    KeSetEvent(&Adapter->WorkerEvent, IO_NETWORK_INCREMENT, FALSE);
}

static VOID
NTAPI
RtwMiniportCancelSend(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ PVOID CancelId)
{
    UNREFERENCED_PARAMETER(MiniportAdapterContext);
    UNREFERENCED_PARAMETER(CancelId);
}

static VOID
RtwFlushTxQueue(
    _In_ PRTW_ADAPTER Adapter,
    _In_ NDIS_STATUS Status)
{
    PNET_BUFFER_LIST Nbl;

    while ((Nbl = RtwDequeueNbl(Adapter)) != NULL)
    {
        RtwCompleteNbls(Adapter, Nbl, Status, FALSE);
        InterlockedDecrement(&Adapter->TxPending);
    }
}

static NDIS_STATUS
RtwSetAttributes(
    _In_ PRTW_ADAPTER Adapter)
{
    NDIS_MINIPORT_ADAPTER_REGISTRATION_ATTRIBUTES Registration;
    NDIS_MINIPORT_ADAPTER_GENERAL_ATTRIBUTES General;
    NDIS_STATUS Status;

    RtlZeroMemory(&Registration, sizeof(Registration));
    Registration.Header.Type = NDIS_OBJECT_TYPE_MINIPORT_ADAPTER_REGISTRATION_ATTRIBUTES;
    Registration.Header.Revision = NDIS_MINIPORT_ADAPTER_REGISTRATION_ATTRIBUTES_REVISION_1;
    Registration.Header.Size = sizeof(Registration);
    Registration.MiniportAdapterContext = Adapter;
    Registration.AttributeFlags = NDIS_MINIPORT_ATTRIBUTES_HARDWARE_DEVICE |
                                  NDIS_MINIPORT_ATTRIBUTES_BUS_MASTER |
                                  NDIS_MINIPORT_ATTRIBUTES_NO_HALT_ON_SUSPEND |
                                  NDIS_MINIPORT_ATTRIBUTES_SURPRISE_REMOVE_OK;
    Registration.InterfaceType = NdisInterfacePci;

    Status = NdisMSetMiniportAttributes(Adapter->MiniportAdapterHandle,
                                        (PNDIS_MINIPORT_ADAPTER_ATTRIBUTES)&Registration);
    if (Status != NDIS_STATUS_SUCCESS)
        return Status;

    RtlZeroMemory(&General, sizeof(General));
    General.Header.Type = NDIS_OBJECT_TYPE_MINIPORT_ADAPTER_GENERAL_ATTRIBUTES;
    General.Header.Revision = NDIS_MINIPORT_ADAPTER_GENERAL_ATTRIBUTES_REVISION_1;
    General.Header.Size = sizeof(General);
    General.MediaType = NdisMediumNative802_11;
    General.PhysicalMediumType = NdisPhysicalMediumNative802_11;
    General.MtuSize = RTW_MTU_SIZE;
    General.MaxXmitLinkSpeed = RTW_LINK_SPEED_BPS;
    General.MaxRcvLinkSpeed = RTW_LINK_SPEED_BPS;
    General.XmitLinkSpeed = NDIS_LINK_SPEED_UNKNOWN;
    General.RcvLinkSpeed = NDIS_LINK_SPEED_UNKNOWN;
    General.MediaConnectState = MediaConnectStateDisconnected;
    General.MediaDuplexState = MediaDuplexStateFull;
    General.LookaheadSize = RTW_MAX_80211_FRAME;
    General.MacOptions = NDIS_MAC_OPTION_COPY_LOOKAHEAD_DATA |
                         NDIS_MAC_OPTION_TRANSFERS_NOT_PEND |
                         NDIS_MAC_OPTION_NO_LOOPBACK;
    General.SupportedPacketFilters = NDIS_PACKET_TYPE_DIRECTED |
                                     NDIS_PACKET_TYPE_MULTICAST |
                                     NDIS_PACKET_TYPE_ALL_MULTICAST |
                                     NDIS_PACKET_TYPE_BROADCAST;
    General.MaxMulticastListSize = 32;
    General.MacAddressLength = RTW_ADDRESS_LENGTH;
    RtlCopyMemory(General.PermanentMacAddress, Adapter->PermanentAddress, RTW_ADDRESS_LENGTH);
    RtlCopyMemory(General.CurrentMacAddress, Adapter->CurrentAddress, RTW_ADDRESS_LENGTH);
    General.AccessType = NET_IF_ACCESS_BROADCAST;
    General.DirectionType = NET_IF_DIRECTION_SENDRECEIVE;
    General.ConnectionType = NET_IF_CONNECTION_DEDICATED;
    General.IfType = IF_TYPE_IEEE80211;
    General.IfConnectorPresent = TRUE;
    General.SupportedOidList = RtwSupportedOids;
    General.SupportedOidListLength = RtwSupportedOidCount * sizeof(NDIS_OID);

    return NdisMSetMiniportAttributes(Adapter->MiniportAdapterHandle,
                                      (PNDIS_MINIPORT_ADAPTER_ATTRIBUTES)&General);
}

static VOID
RtwReleaseAdapter(
    _In_ PRTW_ADAPTER Adapter)
{
    if (Adapter->CommandThread)
    {
        Adapter->CommandStop = TRUE;
        RtwWakeCommand(Adapter);
        KeWaitForSingleObject(&Adapter->CommandStopped, Executive, KernelMode, FALSE, NULL);
        ObDereferenceObject(Adapter->CommandThread);
        Adapter->CommandThread = NULL;
    }

    Adapter->Halting = TRUE;
    Adapter->DataPathRunning = FALSE;

    if (Adapter->WorkerThread)
    {
        Adapter->WorkerStop = TRUE;
        KeSetEvent(&Adapter->WorkerEvent, IO_NETWORK_INCREMENT, FALSE);
        KeWaitForSingleObject(&Adapter->WorkerStopped, Executive, KernelMode, FALSE, NULL);
        ObDereferenceObject(Adapter->WorkerThread);
        Adapter->WorkerThread = NULL;
    }

    RtwFlushTxQueue(Adapter, NDIS_STATUS_FAILURE);
    if (Adapter->PowerOn)
        RtwMacPowerOff(Adapter);
    RtwPciCleanup(Adapter);

    if (Adapter->RxNblPool)
        NdisFreeNetBufferListPool(Adapter->RxNblPool);
    if (Adapter->Firmware)
        ExFreePoolWithTag(Adapter->Firmware, RTW_TAG);

    NdisFreeSpinLock(&Adapter->TxQueueLock);
    NdisFreeSpinLock(&Adapter->Lock);
    ExFreePoolWithTag(Adapter, RTW_TAG);
}

static NDIS_STATUS
NTAPI
RtwMiniportInitializeEx(
    _In_ NDIS_HANDLE MiniportAdapterHandle,
    _In_ NDIS_HANDLE MiniportDriverContext,
    _In_ PNDIS_MINIPORT_INIT_PARAMETERS InitParameters)
{
    PRTW_ADAPTER Adapter;
    NET_BUFFER_LIST_POOL_PARAMETERS PoolParams;
    NDIS_STATUS Status;
    NTSTATUS NtStatus;
    HANDLE ThreadHandle;

    UNREFERENCED_PARAMETER(MiniportDriverContext);

    Adapter = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Adapter), RTW_TAG);
    if (!Adapter)
        return NDIS_STATUS_RESOURCES;

    RtlZeroMemory(Adapter, sizeof(*Adapter));
    Adapter->MiniportAdapterHandle = MiniportAdapterHandle;
    Adapter->OperationMode = DOT11_OPERATION_MODE_EXTENSIBLE_STATION;
    Adapter->CurrentPhyType = dot11_phy_type_erp;
    Adapter->CurrentChannel = 1;
    Adapter->RtsThreshold = 2347;
    Adapter->FragmentationThreshold = 2346;
    Adapter->RadioOn = TRUE;
    Adapter->AutoConfigEnabled = TRUE;
    Adapter->AuthAlgorithm = DOT11_AUTH_ALGO_80211_OPEN;
    Adapter->UnicastCipher = DOT11_CIPHER_ALGO_NONE;
    Adapter->MulticastCipher = DOT11_CIPHER_ALGO_NONE;
    Adapter->DesiredBssType = dot11_BSS_type_infrastructure;
    Adapter->SoftwareCrypto = TRUE;

    NdisAllocateSpinLock(&Adapter->Lock);
    NdisAllocateSpinLock(&Adapter->TxQueueLock);
    ExInitializeFastMutex(&Adapter->TxLock);
    ExInitializeFastMutex(&Adapter->RxLock);
    KeInitializeEvent(&Adapter->CommandEvent, SynchronizationEvent, FALSE);
    KeInitializeEvent(&Adapter->CommandStopped, NotificationEvent, FALSE);
    KeInitializeEvent(&Adapter->WorkerEvent, SynchronizationEvent, FALSE);
    KeInitializeEvent(&Adapter->WorkerStopped, NotificationEvent, FALSE);
    KeInitializeEvent(&Adapter->AssocEvent, SynchronizationEvent, FALSE);

    RtlZeroMemory(&PoolParams, sizeof(PoolParams));
    PoolParams.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    PoolParams.Header.Revision = NET_BUFFER_LIST_POOL_PARAMETERS_REVISION_1;
    PoolParams.Header.Size = sizeof(PoolParams);
    PoolParams.ProtocolId = NDIS_PROTOCOL_ID_DEFAULT;
    PoolParams.fAllocateNetBuffer = TRUE;
    PoolParams.PoolTag = RTW_TAG;
    Adapter->RxNblPool = NdisAllocateNetBufferListPool(MiniportAdapterHandle, &PoolParams);
    if (!Adapter->RxNblPool)
    {
        RtwReleaseAdapter(Adapter);
        return NDIS_STATUS_RESOURCES;
    }

    Status = RtwPciMapResources(Adapter, InitParameters->AllocatedResources);
    if (Status != NDIS_STATUS_SUCCESS)
    {
        RtwReleaseAdapter(Adapter);
        return Status;
    }

    Status = RtwSetAttributes(Adapter);
    if (Status != NDIS_STATUS_SUCCESS)
    {
        RtwReleaseAdapter(Adapter);
        return Status;
    }

    Status = RtwPciInitRings(Adapter);
    if (Status != NDIS_STATUS_SUCCESS)
    {
        RtwReleaseAdapter(Adapter);
        return Status;
    }

    NtStatus = RtwMacPowerOn(Adapter);
    if (!NT_SUCCESS(NtStatus))
    {
        DPRINT1("RTW8821CE: RtwMacPowerOn failed 0x%08lx\n", NtStatus);
        RtwReleaseAdapter(Adapter);
        return NDIS_STATUS_HARD_ERRORS;
    }

    NtStatus = RtwReadEfuse(Adapter);
    if (!NT_SUCCESS(NtStatus))
    {
        DPRINT1("RTW8821CE: RtwReadEfuse failed 0x%08lx\n", NtStatus);
        RtwReleaseAdapter(Adapter);
        return NDIS_STATUS_HARD_ERRORS;
    }

    RtwSetAttributes(Adapter);
    RtwPciSetupHardwareRings(Adapter);

    NtStatus = RtwLoadFirmware(Adapter);
    if (NT_SUCCESS(NtStatus))
    {
        NtStatus = RtwDownloadFirmware(Adapter);
        if (!NT_SUCCESS(NtStatus))
            DPRINT1("RTW8821CE: RtwDownloadFirmware failed 0x%08lx (continuing)\n", NtStatus);
    }

    NtStatus = RtwMacInit(Adapter);
    if (!NT_SUCCESS(NtStatus))
    {
        DPRINT1("RTW8821CE: RtwMacInit failed 0x%08lx\n", NtStatus);
        RtwReleaseAdapter(Adapter);
        return NDIS_STATUS_HARD_ERRORS;
    }

    NtStatus = RtwPhyInit(Adapter);
    if (!NT_SUCCESS(NtStatus))
    {
        DPRINT1("RTW8821CE: RtwPhyInit failed 0x%08lx\n", NtStatus);
        RtwReleaseAdapter(Adapter);
        return NDIS_STATUS_HARD_ERRORS;
    }

    RtwPciSetupHardwareRings(Adapter);

    Status = RtwPciRegisterInterrupt(Adapter);
    if (Status != NDIS_STATUS_SUCCESS)
    {
        RtwReleaseAdapter(Adapter);
        return Status;
    }

    NtStatus = PsCreateSystemThread(&ThreadHandle, THREAD_ALL_ACCESS, NULL, NULL, NULL, RtwWorkerThread, Adapter);
    if (!NT_SUCCESS(NtStatus))
    {
        RtwReleaseAdapter(Adapter);
        return NDIS_STATUS_RESOURCES;
    }
    ObReferenceObjectByHandle(ThreadHandle, THREAD_ALL_ACCESS, *PsThreadType, KernelMode, (PVOID *)&Adapter->WorkerThread, NULL);
    ZwClose(ThreadHandle);

    NtStatus = PsCreateSystemThread(&ThreadHandle, THREAD_ALL_ACCESS, NULL, NULL, NULL, RtwCommandThread, Adapter);
    if (!NT_SUCCESS(NtStatus))
    {
        RtwReleaseAdapter(Adapter);
        return NDIS_STATUS_RESOURCES;
    }
    ObReferenceObjectByHandle(ThreadHandle, THREAD_ALL_ACCESS, *PsThreadType, KernelMode, (PVOID *)&Adapter->CommandThread, NULL);
    ZwClose(ThreadHandle);

    RtwPciEnableInterrupts(Adapter);
    Adapter->DataPathRunning = TRUE;
    DPRINT1("RTW8821CE: miniport initialized successfully\n");
    return NDIS_STATUS_SUCCESS;
}

static VOID
NTAPI
RtwMiniportHaltEx(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ NDIS_HALT_ACTION HaltAction)
{
    UNREFERENCED_PARAMETER(HaltAction);
    RtwReleaseAdapter(MiniportAdapterContext);
}

static NDIS_STATUS
NTAPI
RtwMiniportPause(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ PNDIS_MINIPORT_PAUSE_PARAMETERS PauseParameters)
{
    PRTW_ADAPTER Adapter = MiniportAdapterContext;

    UNREFERENCED_PARAMETER(PauseParameters);
    Adapter->DataPathRunning = FALSE;
    RtwFlushTxQueue(Adapter, NDIS_STATUS_PAUSED);
    return NDIS_STATUS_SUCCESS;
}

static NDIS_STATUS
NTAPI
RtwMiniportRestart(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ PNDIS_MINIPORT_RESTART_PARAMETERS RestartParameters)
{
    PRTW_ADAPTER Adapter = MiniportAdapterContext;

    UNREFERENCED_PARAMETER(RestartParameters);
    Adapter->DataPathRunning = TRUE;
    return NDIS_STATUS_SUCCESS;
}

static VOID
NTAPI
RtwMiniportDevicePnPEventNotify(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ PNET_DEVICE_PNP_EVENT NetDevicePnPEvent)
{
    UNREFERENCED_PARAMETER(MiniportAdapterContext);
    UNREFERENCED_PARAMETER(NetDevicePnPEvent);
}

static VOID
NTAPI
RtwMiniportShutdownEx(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ NDIS_SHUTDOWN_ACTION ShutdownAction)
{
    PRTW_ADAPTER Adapter = MiniportAdapterContext;

    UNREFERENCED_PARAMETER(ShutdownAction);
    Adapter->Halting = TRUE;
    RtwPciDisableInterrupts(Adapter);
}

static VOID
NTAPI
RtwMiniportDriverUnload(
    _In_ PDRIVER_OBJECT DriverObject)
{
    UNREFERENCED_PARAMETER(DriverObject);

    if (RtwMiniportDriverHandle)
    {
        NdisMDeregisterMiniportDriver(RtwMiniportDriverHandle);
        RtwMiniportDriverHandle = NULL;
    }
}

NTSTATUS
NTAPI
DriverEntry(
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PUNICODE_STRING RegistryPath)
{
    NDIS_MINIPORT_DRIVER_CHARACTERISTICS Chars;
    NDIS_STATUS Status;

    RtlZeroMemory(&Chars, sizeof(Chars));
    Chars.Header.Type = NDIS_OBJECT_TYPE_MINIPORT_DRIVER_CHARACTERISTICS;
    Chars.Header.Revision = NDIS_MINIPORT_DRIVER_CHARACTERISTICS_REVISION_2;
    Chars.Header.Size = sizeof(Chars);
    Chars.MajorNdisVersion = 6;
    Chars.MinorNdisVersion = 20;
    Chars.MajorDriverVersion = 1;
    Chars.MinorDriverVersion = 0;
    Chars.InitializeHandlerEx = RtwMiniportInitializeEx;
    Chars.HaltHandlerEx = RtwMiniportHaltEx;
    Chars.UnloadHandler = RtwMiniportDriverUnload;
    Chars.PauseHandler = RtwMiniportPause;
    Chars.RestartHandler = RtwMiniportRestart;
    Chars.OidRequestHandler = RtwMiniportOidRequest;
    Chars.CancelOidRequestHandler = RtwMiniportCancelOidRequest;
    Chars.SendNetBufferListsHandler = RtwMiniportSendNetBufferLists;
    Chars.ReturnNetBufferListsHandler = RtwMiniportReturnNetBufferLists;
    Chars.CancelSendHandler = RtwMiniportCancelSend;
    Chars.DevicePnPEventNotifyHandler = RtwMiniportDevicePnPEventNotify;
    Chars.ShutdownHandlerEx = RtwMiniportShutdownEx;

    Status = NdisMRegisterMiniportDriver(DriverObject,
                                         RegistryPath,
                                         NULL,
                                         &Chars,
                                         &RtwMiniportDriverHandle);
    if (Status != NDIS_STATUS_SUCCESS)
    {
        DPRINT1("RTW8821CE: NdisMRegisterMiniportDriver failed 0x%08x\n", Status);
        return Status;
    }

    return STATUS_SUCCESS;
}
