/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     NDIS 6.20 and Native 802.11 OID handling
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 */

#include "rtw8821ce.h"

#define NDEBUG
#include <debug.h>

NDIS_OID RtwSupportedOids[] =
{
    OID_GEN_SUPPORTED_LIST,
    OID_GEN_HARDWARE_STATUS,
    OID_GEN_MEDIA_SUPPORTED,
    OID_GEN_MEDIA_IN_USE,
    OID_GEN_MAXIMUM_FRAME_SIZE,
    OID_GEN_MAXIMUM_TOTAL_SIZE,
    OID_GEN_TRANSMIT_BLOCK_SIZE,
    OID_GEN_RECEIVE_BLOCK_SIZE,
    OID_GEN_TRANSMIT_BUFFER_SPACE,
    OID_GEN_RECEIVE_BUFFER_SPACE,
    OID_GEN_VENDOR_ID,
    OID_GEN_VENDOR_DESCRIPTION,
    OID_GEN_VENDOR_DRIVER_VERSION,
    OID_GEN_DRIVER_VERSION,
    OID_GEN_PHYSICAL_MEDIUM,
    OID_GEN_CURRENT_PACKET_FILTER,
    OID_GEN_CURRENT_LOOKAHEAD,
    OID_GEN_MAXIMUM_LOOKAHEAD,
    OID_GEN_LINK_SPEED,
    OID_GEN_MEDIA_CONNECT_STATUS,
    OID_GEN_MAXIMUM_SEND_PACKETS,
    OID_GEN_MAC_OPTIONS,
    OID_GEN_XMIT_OK,
    OID_GEN_RCV_OK,
    OID_GEN_XMIT_ERROR,
    OID_GEN_RCV_ERROR,
    OID_GEN_RCV_NO_BUFFER,
    OID_GEN_STATISTICS,
    OID_DOT11_MPDU_MAX_LENGTH,
    OID_DOT11_OPERATION_MODE_CAPABILITY,
    OID_DOT11_CURRENT_OPERATION_MODE,
    OID_DOT11_CURRENT_PACKET_FILTER,
    OID_DOT11_CURRENT_PHY_TYPE,
    OID_DOT11_SUPPORTED_PHY_TYPES,
    OID_DOT11_NIC_POWER_STATE,
    OID_DOT11_HARDWARE_PHY_STATE,
    OID_DOT11_MAC_ADDRESS,
    OID_DOT11_PERMANENT_ADDRESS,
    OID_DOT11_CURRENT_ADDRESS,
    OID_DOT11_OPERATIONAL_RATE_SET,
    OID_DOT11_BEACON_PERIOD,
    OID_DOT11_CURRENT_CHANNEL_NUMBER,
    OID_DOT11_RTS_THRESHOLD,
    OID_DOT11_FRAGMENTATION_THRESHOLD,
    OID_DOT11_AUTO_CONFIG_ENABLED,
    OID_DOT11_SCAN_REQUEST,
    OID_DOT11_ENUM_BSS_LIST,
    OID_DOT11_FLUSH_BSS_LIST,
    OID_DOT11_DESIRED_SSID_LIST,
    OID_DOT11_DESIRED_BSSID_LIST,
    OID_DOT11_DESIRED_BSS_TYPE,
    OID_DOT11_CONNECT_REQUEST,
    OID_DOT11_DISCONNECT_REQUEST,
    OID_DOT11_RESET_REQUEST,
    OID_DOT11_ENABLED_AUTHENTICATION_ALGORITHM,
    OID_DOT11_ENABLED_UNICAST_CIPHER_ALGORITHM,
    OID_DOT11_ENABLED_MULTICAST_CIPHER_ALGORITHM,
    OID_DOT11_CIPHER_DEFAULT_KEY,
    OID_DOT11_CIPHER_DEFAULT_KEY_ID,
    OID_DOT11_CIPHER_KEY_MAPPING_KEY,
};

ULONG RtwSupportedOidCount = RTL_NUMBER_OF(RtwSupportedOids);

static NDIS_STATUS
RtwQueryBuffer(
    _In_ PNDIS_OID_REQUEST Request,
    _In_reads_bytes_(Length) const VOID *Data,
    _In_ ULONG Length)
{
    if (Request->DATA.QUERY_INFORMATION.InformationBufferLength < Length)
    {
        Request->DATA.QUERY_INFORMATION.BytesNeeded = Length;
        return NDIS_STATUS_BUFFER_TOO_SHORT;
    }

    RtlCopyMemory(Request->DATA.QUERY_INFORMATION.InformationBuffer, Data, Length);
    Request->DATA.QUERY_INFORMATION.BytesWritten = Length;
    return NDIS_STATUS_SUCCESS;
}

static NDIS_STATUS
RtwQueryUlong(
    _In_ PNDIS_OID_REQUEST Request,
    _In_ ULONG Value)
{
    return RtwQueryBuffer(Request, &Value, sizeof(Value));
}

static NDIS_STATUS
RtwQueryCounter(
    _In_ PNDIS_OID_REQUEST Request,
    _In_ ULONG64 Value)
{
    if (Request->DATA.QUERY_INFORMATION.InformationBufferLength >= sizeof(ULONG64))
        return RtwQueryBuffer(Request, &Value, sizeof(ULONG64));
    return RtwQueryUlong(Request, (ULONG)Value);
}

static NDIS_STATUS
RtwQueryOid(
    _In_ PRTW_ADAPTER Adapter,
    _In_ PNDIS_OID_REQUEST Request)
{
    static const char VendorDesc[] = "Realtek RTL8821CE 802.11ac PCIe Adapter";
    static const UCHAR Rates[] = { 2, 4, 11, 22, 12, 18, 24, 36, 48, 72, 96, 108 };

    switch (Request->DATA.QUERY_INFORMATION.Oid)
    {
        case OID_GEN_SUPPORTED_LIST:
            return RtwQueryBuffer(Request, RtwSupportedOids, sizeof(RtwSupportedOids));

        case OID_GEN_HARDWARE_STATUS:
            return RtwQueryUlong(Request, NdisHardwareStatusReady);

        case OID_GEN_MEDIA_SUPPORTED:
        case OID_GEN_MEDIA_IN_USE:
            return RtwQueryUlong(Request, NdisMediumNative802_11);

        case OID_GEN_PHYSICAL_MEDIUM:
            return RtwQueryUlong(Request, NdisPhysicalMediumNative802_11);

        case OID_GEN_MAXIMUM_FRAME_SIZE:
        case OID_GEN_TRANSMIT_BLOCK_SIZE:
        case OID_GEN_RECEIVE_BLOCK_SIZE:
            return RtwQueryUlong(Request, RTW_MTU_SIZE);

        case OID_GEN_MAXIMUM_TOTAL_SIZE:
        case OID_GEN_CURRENT_LOOKAHEAD:
        case OID_GEN_MAXIMUM_LOOKAHEAD:
        case OID_DOT11_MPDU_MAX_LENGTH:
            return RtwQueryUlong(Request, RTW_MAX_80211_FRAME);

        case OID_GEN_TRANSMIT_BUFFER_SPACE:
            return RtwQueryUlong(Request, RTW_TX_QUEUE_DEPTH * RTW_MAX_80211_FRAME);

        case OID_GEN_RECEIVE_BUFFER_SPACE:
            return RtwQueryUlong(Request, RTW_RX_QUEUE_DEPTH * RTW_MAX_80211_FRAME);

        case OID_GEN_VENDOR_ID:
            return RtwQueryUlong(Request, 0x0010EC);

        case OID_GEN_VENDOR_DESCRIPTION:
            return RtwQueryBuffer(Request, VendorDesc, sizeof(VendorDesc));

        case OID_GEN_VENDOR_DRIVER_VERSION:
            return RtwQueryUlong(Request, 0x00010000);

        case OID_GEN_DRIVER_VERSION:
            return RtwQueryUlong(Request, 0x0614);

        case OID_GEN_CURRENT_PACKET_FILTER:
        case OID_DOT11_CURRENT_PACKET_FILTER:
            return RtwQueryUlong(Request, Adapter->PacketFilter);

        case OID_GEN_LINK_SPEED:
            return RtwQueryUlong(Request, (ULONG)(RTW_LINK_SPEED_BPS / 100));

        case OID_GEN_MEDIA_CONNECT_STATUS:
            return RtwQueryUlong(Request,
                                 Adapter->LinkState == RtwLinkAssociated ? NdisMediaStateConnected : NdisMediaStateDisconnected);

        case OID_GEN_MAXIMUM_SEND_PACKETS:
            return RtwQueryUlong(Request, 16);

        case OID_GEN_MAC_OPTIONS:
            return RtwQueryUlong(Request,
                                 NDIS_MAC_OPTION_COPY_LOOKAHEAD_DATA |
                                 NDIS_MAC_OPTION_TRANSFERS_NOT_PEND |
                                 NDIS_MAC_OPTION_NO_LOOPBACK);

        case OID_GEN_XMIT_OK:
            return RtwQueryCounter(Request, Adapter->TxOk);

        case OID_GEN_RCV_OK:
            return RtwQueryCounter(Request, Adapter->RxOk);

        case OID_GEN_XMIT_ERROR:
            return RtwQueryCounter(Request, Adapter->TxError);

        case OID_GEN_RCV_ERROR:
            return RtwQueryCounter(Request, Adapter->RxError);

        case OID_GEN_RCV_NO_BUFFER:
            return RtwQueryCounter(Request, 0);

        case OID_GEN_STATISTICS:
        {
            NDIS_STATISTICS_INFO Stats;
            RtlZeroMemory(&Stats, sizeof(Stats));
            Stats.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
            Stats.Header.Revision = NDIS_STATISTICS_INFO_REVISION_1;
            Stats.Header.Size = sizeof(Stats);
            Stats.SupportedStatistics = NDIS_STATISTICS_FLAGS_VALID_BYTES_RCV |
                                        NDIS_STATISTICS_FLAGS_VALID_BYTES_XMIT |
                                        NDIS_STATISTICS_FLAGS_VALID_RCV_ERROR |
                                        NDIS_STATISTICS_FLAGS_VALID_XMIT_ERROR |
                                        NDIS_STATISTICS_FLAGS_VALID_DIRECTED_FRAMES_RCV |
                                        NDIS_STATISTICS_FLAGS_VALID_DIRECTED_FRAMES_XMIT;
            Stats.ifHCInOctets = Adapter->RxBytes;
            Stats.ifHCInUcastPkts = Adapter->RxOk;
            Stats.ifInErrors = Adapter->RxError;
            Stats.ifHCOutOctets = Adapter->TxBytes;
            Stats.ifHCOutUcastPkts = Adapter->TxOk;
            Stats.ifOutErrors = Adapter->TxError;
            return RtwQueryBuffer(Request, &Stats, sizeof(Stats));
        }

        case OID_DOT11_OPERATION_MODE_CAPABILITY:
        {
            DOT11_OPERATION_MODE_CAPABILITY Cap;
            RtlZeroMemory(&Cap, sizeof(Cap));
            Cap.uMajorVersion = 2;
            Cap.uNumOfTXBuffers = RTW_TX_QUEUE_DEPTH;
            Cap.uNumOfRXBuffers = RTW_RX_QUEUE_DEPTH;
            Cap.uOpModeCapability = DOT11_OPERATION_MODE_EXTENSIBLE_STATION;
            return RtwQueryBuffer(Request, &Cap, sizeof(Cap));
        }

        case OID_DOT11_CURRENT_OPERATION_MODE:
        {
            DOT11_CURRENT_OPERATION_MODE Mode;
            RtlZeroMemory(&Mode, sizeof(Mode));
            Mode.uCurrentOpMode = Adapter->OperationMode;
            return RtwQueryBuffer(Request, &Mode, sizeof(Mode));
        }

        case OID_DOT11_CURRENT_PHY_TYPE:
            return RtwQueryUlong(Request, (ULONG)Adapter->CurrentPhyType);

        case OID_DOT11_SUPPORTED_PHY_TYPES:
        {
            UCHAR Buf[FIELD_OFFSET(DOT11_PHY_TYPE_LIST, dot11PhyType) + 2 * sizeof(DOT11_PHY_TYPE)];
            PDOT11_PHY_TYPE_LIST List = (PDOT11_PHY_TYPE_LIST)Buf;
            RtlZeroMemory(Buf, sizeof(Buf));
            List->Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
            List->Header.Revision = DOT11_PHY_TYPE_LIST_REVISION_1;
            List->Header.Size = sizeof(DOT11_PHY_TYPE_LIST);
            List->uNumOfEntries = 2;
            List->uTotalNumOfEntries = 2;
            List->dot11PhyType[0] = dot11_phy_type_erp;
            List->dot11PhyType[1] = dot11_phy_type_ofdm;
            return RtwQueryBuffer(Request, Buf, sizeof(Buf));
        }

        case OID_DOT11_NIC_POWER_STATE:
        case OID_DOT11_HARDWARE_PHY_STATE:
        {
            BOOLEAN On = Adapter->RadioOn;
            return RtwQueryBuffer(Request, &On, sizeof(On));
        }

        case OID_DOT11_MAC_ADDRESS:
        case OID_DOT11_CURRENT_ADDRESS:
            return RtwQueryBuffer(Request, Adapter->CurrentAddress, RTW_ADDRESS_LENGTH);

        case OID_DOT11_PERMANENT_ADDRESS:
            return RtwQueryBuffer(Request, Adapter->PermanentAddress, RTW_ADDRESS_LENGTH);

        case OID_DOT11_OPERATIONAL_RATE_SET:
        {
            DOT11_RATE_SET RateSet;
            RtlZeroMemory(&RateSet, sizeof(RateSet));
            RateSet.uRateSetLength = sizeof(Rates);
            RtlCopyMemory(RateSet.ucRateSet, Rates, sizeof(Rates));
            return RtwQueryBuffer(Request, &RateSet, sizeof(RateSet));
        }

        case OID_DOT11_BEACON_PERIOD:
            return RtwQueryUlong(Request, 100);

        case OID_DOT11_CURRENT_CHANNEL_NUMBER:
            return RtwQueryUlong(Request, Adapter->CurrentChannel);

        case OID_DOT11_RTS_THRESHOLD:
            return RtwQueryUlong(Request, Adapter->RtsThreshold);

        case OID_DOT11_FRAGMENTATION_THRESHOLD:
            return RtwQueryUlong(Request, Adapter->FragmentationThreshold);

        case OID_DOT11_AUTO_CONFIG_ENABLED:
            return RtwQueryUlong(Request, Adapter->AutoConfigEnabled ? 1 : 0);

        case OID_DOT11_ENUM_BSS_LIST:
        {
            ULONG Written, Needed = 0;
            Written = RtwBuildBssList(Adapter,
                                      Request->DATA.QUERY_INFORMATION.InformationBuffer,
                                      Request->DATA.QUERY_INFORMATION.InformationBufferLength,
                                      &Needed);
            if (!Written)
            {
                Request->DATA.QUERY_INFORMATION.BytesNeeded = Needed;
                return NDIS_STATUS_BUFFER_TOO_SHORT;
            }
            Request->DATA.QUERY_INFORMATION.BytesWritten = Written;
            return NDIS_STATUS_SUCCESS;
        }

        case OID_DOT11_ENABLED_AUTHENTICATION_ALGORITHM:
            return RtwQueryUlong(Request, (ULONG)Adapter->AuthAlgorithm);

        case OID_DOT11_ENABLED_UNICAST_CIPHER_ALGORITHM:
            return RtwQueryUlong(Request, (ULONG)Adapter->UnicastCipher);

        case OID_DOT11_ENABLED_MULTICAST_CIPHER_ALGORITHM:
            return RtwQueryUlong(Request, (ULONG)Adapter->MulticastCipher);

        case OID_DOT11_CIPHER_DEFAULT_KEY_ID:
            return RtwQueryUlong(Request, Adapter->DefaultKeyId);

        default:
            return NDIS_STATUS_NOT_SUPPORTED;
    }
}

static NDIS_STATUS
RtwSetOid(
    _In_ PRTW_ADAPTER Adapter,
    _In_ PNDIS_OID_REQUEST Request)
{
    PVOID Buf = Request->DATA.SET_INFORMATION.InformationBuffer;
    ULONG Len = Request->DATA.SET_INFORMATION.InformationBufferLength;

    switch (Request->DATA.SET_INFORMATION.Oid)
    {
        case OID_GEN_CURRENT_PACKET_FILTER:
        case OID_DOT11_CURRENT_PACKET_FILTER:
            if (Len < sizeof(ULONG))
                return NDIS_STATUS_INVALID_LENGTH;
            Adapter->PacketFilter = *(PULONG)Buf;
            Request->DATA.SET_INFORMATION.BytesRead = sizeof(ULONG);
            return NDIS_STATUS_SUCCESS;

        case OID_GEN_CURRENT_LOOKAHEAD:
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_CURRENT_OPERATION_MODE:
            if (Len < sizeof(DOT11_CURRENT_OPERATION_MODE))
                return NDIS_STATUS_INVALID_LENGTH;
            Adapter->OperationMode = ((PDOT11_CURRENT_OPERATION_MODE)Buf)->uCurrentOpMode;
            Request->DATA.SET_INFORMATION.BytesRead = sizeof(DOT11_CURRENT_OPERATION_MODE);
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_NIC_POWER_STATE:
            if (Len < sizeof(BOOLEAN))
                return NDIS_STATUS_INVALID_LENGTH;
            Adapter->RadioOn = *(PBOOLEAN)Buf;
            Request->DATA.SET_INFORMATION.BytesRead = sizeof(BOOLEAN);
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_CURRENT_CHANNEL_NUMBER:
            if (Len < sizeof(ULONG))
                return NDIS_STATUS_INVALID_LENGTH;
            RtwSetChannel(Adapter, (UCHAR)(*(PULONG)Buf), RTW_BW_20M);
            Request->DATA.SET_INFORMATION.BytesRead = sizeof(ULONG);
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_SCAN_REQUEST:
            Adapter->ScanPending = TRUE;
            RtwWakeCommand(Adapter);
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_FLUSH_BSS_LIST:
            RtwFlushBssTable(Adapter);
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_DESIRED_SSID_LIST:
            if (Len >= sizeof(DOT11_SSID_LIST))
            {
                PDOT11_SSID_LIST List = Buf;
                if (List->uNumOfEntries > 0 && List->SSIDs[0].uSSIDLength <= DOT11_SSID_MAX_LENGTH)
                {
                    Adapter->DesiredSsidLength = List->SSIDs[0].uSSIDLength;
                    RtlCopyMemory(Adapter->DesiredSsid, List->SSIDs[0].ucSSID, Adapter->DesiredSsidLength);
                }
                else
                {
                    Adapter->DesiredSsidLength = 0;
                }
            }
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_DESIRED_BSSID_LIST:
            if (Len >= sizeof(DOT11_BSSID_LIST))
            {
                static const UCHAR Wildcard[RTW_ADDRESS_LENGTH] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
                PDOT11_BSSID_LIST List = Buf;
                if (List->uNumOfEntries > 0 &&
                    !RtlEqualMemory(List->BSSIDs[0], Wildcard, RTW_ADDRESS_LENGTH))
                {
                    RtlCopyMemory(Adapter->DesiredBssid, List->BSSIDs[0], RTW_ADDRESS_LENGTH);
                    Adapter->HasDesiredBssid = TRUE;
                }
                else
                {
                    Adapter->HasDesiredBssid = FALSE;
                }
            }
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_DESIRED_BSS_TYPE:
            if (Len >= sizeof(DOT11_BSS_TYPE))
                Adapter->DesiredBssType = *(PDOT11_BSS_TYPE)Buf;
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_CONNECT_REQUEST:
            Adapter->ConnectPending = TRUE;
            RtwWakeCommand(Adapter);
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_DISCONNECT_REQUEST:
            Adapter->DisconnectPending = TRUE;
            RtwWakeCommand(Adapter);
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_ENABLED_AUTHENTICATION_ALGORITHM:
            if (Len >= sizeof(DOT11_AUTH_ALGORITHM_LIST))
            {
                PDOT11_AUTH_ALGORITHM_LIST List = Buf;
                if (List->uNumOfEntries > 0)
                    Adapter->AuthAlgorithm = List->AlgorithmIds[0];
            }
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_ENABLED_UNICAST_CIPHER_ALGORITHM:
            if (Len >= sizeof(DOT11_CIPHER_ALGORITHM_LIST))
            {
                PDOT11_CIPHER_ALGORITHM_LIST List = Buf;
                if (List->uNumOfEntries > 0)
                    Adapter->UnicastCipher = List->AlgorithmIds[0];
            }
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_ENABLED_MULTICAST_CIPHER_ALGORITHM:
            if (Len >= sizeof(DOT11_CIPHER_ALGORITHM_LIST))
            {
                PDOT11_CIPHER_ALGORITHM_LIST List = Buf;
                if (List->uNumOfEntries > 0)
                    Adapter->MulticastCipher = List->AlgorithmIds[0];
            }
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_CIPHER_DEFAULT_KEY_ID:
            if (Len >= sizeof(ULONG))
                Adapter->DefaultKeyId = *(PULONG)Buf & 3;
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_CIPHER_DEFAULT_KEY:
            if (Len >= FIELD_OFFSET(DOT11_CIPHER_DEFAULT_KEY_VALUE, ucKey))
            {
                PDOT11_CIPHER_DEFAULT_KEY_VALUE Key = Buf;
                ULONG Idx = Key->uKeyIndex & 3;
                NdisAcquireSpinLock(&Adapter->Lock);
                if (Key->bDelete)
                {
                    Adapter->GroupKeyValid[Idx] = FALSE;
                }
                else if (Key->AlgorithmId == DOT11_CIPHER_ALGO_CCMP &&
                         Key->usKeyLength >= FIELD_OFFSET(DOT11_KEY_ALGO_CCMP, ucCCMPKey) + 16)
                {
                    PDOT11_KEY_ALGO_CCMP Ccmp = (PDOT11_KEY_ALGO_CCMP)Key->ucKey;
                    if (Ccmp->ulCCMPKeyLength == 16)
                    {
                        RtlCopyMemory(Adapter->GroupKey[Idx], Ccmp->ucCCMPKey, 16);
                        Adapter->GroupKeyValid[Idx] = TRUE;
                        Adapter->GroupRxPn[Idx] = 0;
                    }
                }
                else if (Key->usKeyLength == 16)
                {
                    RtlCopyMemory(Adapter->GroupKey[Idx], Key->ucKey, 16);
                    Adapter->GroupKeyValid[Idx] = TRUE;
                    Adapter->GroupRxPn[Idx] = 0;
                }
                NdisReleaseSpinLock(&Adapter->Lock);
            }
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_CIPHER_KEY_MAPPING_KEY:
            if (Len >= FIELD_OFFSET(DOT11_BYTE_ARRAY, ucBuffer) + FIELD_OFFSET(DOT11_CIPHER_KEY_MAPPING_KEY_VALUE, ucKey))
            {
                PDOT11_BYTE_ARRAY Arr = Buf;
                PDOT11_CIPHER_KEY_MAPPING_KEY_VALUE Key = (PDOT11_CIPHER_KEY_MAPPING_KEY_VALUE)Arr->ucBuffer;
                NdisAcquireSpinLock(&Adapter->Lock);
                if (Key->bDelete)
                {
                    Adapter->PairwiseKeyValid = FALSE;
                }
                else if (Key->AlgorithmId == DOT11_CIPHER_ALGO_CCMP &&
                         Key->usKeyLength >= FIELD_OFFSET(DOT11_KEY_ALGO_CCMP, ucCCMPKey) + 16)
                {
                    PDOT11_KEY_ALGO_CCMP Ccmp = (PDOT11_KEY_ALGO_CCMP)Key->ucKey;
                    if (Ccmp->ulCCMPKeyLength == 16)
                    {
                        RtlCopyMemory(Adapter->PairwiseKey, Ccmp->ucCCMPKey, 16);
                        Adapter->PairwiseKeyValid = TRUE;
                        Adapter->TxPn = 0;
                        Adapter->RxPn = 0;
                    }
                }
                else if (Key->usKeyLength == 16)
                {
                    RtlCopyMemory(Adapter->PairwiseKey, Key->ucKey, 16);
                    Adapter->PairwiseKeyValid = TRUE;
                    Adapter->TxPn = 0;
                    Adapter->RxPn = 0;
                }
                NdisReleaseSpinLock(&Adapter->Lock);
            }
            Request->DATA.SET_INFORMATION.BytesRead = Len;
            return NDIS_STATUS_SUCCESS;

        default:
            return NDIS_STATUS_NOT_SUPPORTED;
    }
}

static NDIS_STATUS
RtwMethodOid(
    _In_ PRTW_ADAPTER Adapter,
    _In_ PNDIS_OID_REQUEST Request)
{
    switch (Request->DATA.METHOD_INFORMATION.Oid)
    {
        case OID_DOT11_RESET_REQUEST:
        {
            DOT11_STATUS_INDICATION StatusInd;
            RtwPerformReset(Adapter);
            if (Request->DATA.METHOD_INFORMATION.OutputBufferLength >= sizeof(StatusInd))
            {
                RtlZeroMemory(&StatusInd, sizeof(StatusInd));
                StatusInd.uStatusType = DOT11_STATUS_RESET_CONFIRM;
                StatusInd.ndisStatus = NDIS_STATUS_SUCCESS;
                RtlCopyMemory(Request->DATA.METHOD_INFORMATION.InformationBuffer, &StatusInd, sizeof(StatusInd));
                Request->DATA.METHOD_INFORMATION.BytesWritten = sizeof(StatusInd);
            }
            return NDIS_STATUS_SUCCESS;
        }

        case OID_DOT11_ENUM_BSS_LIST:
        {
            ULONG Written, Needed = 0;
            Written = RtwBuildBssList(Adapter,
                                      Request->DATA.METHOD_INFORMATION.InformationBuffer,
                                      Request->DATA.METHOD_INFORMATION.OutputBufferLength,
                                      &Needed);
            if (!Written)
            {
                Request->DATA.METHOD_INFORMATION.BytesNeeded = Needed;
                return NDIS_STATUS_BUFFER_TOO_SHORT;
            }
            Request->DATA.METHOD_INFORMATION.BytesWritten = Written;
            return NDIS_STATUS_SUCCESS;
        }

        case OID_DOT11_CONNECT_REQUEST:
            Adapter->ConnectPending = TRUE;
            RtwWakeCommand(Adapter);
            Request->DATA.METHOD_INFORMATION.BytesWritten = 0;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_DISCONNECT_REQUEST:
            Adapter->DisconnectPending = TRUE;
            RtwWakeCommand(Adapter);
            Request->DATA.METHOD_INFORMATION.BytesWritten = 0;
            return NDIS_STATUS_SUCCESS;

        case OID_DOT11_SCAN_REQUEST:
            Adapter->ScanPending = TRUE;
            RtwWakeCommand(Adapter);
            Request->DATA.METHOD_INFORMATION.BytesWritten = 0;
            return NDIS_STATUS_SUCCESS;

        default:
            return NDIS_STATUS_NOT_SUPPORTED;
    }
}

NDIS_STATUS
NTAPI
RtwMiniportOidRequest(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ PNDIS_OID_REQUEST OidRequest)
{
    PRTW_ADAPTER Adapter = MiniportAdapterContext;

    switch (OidRequest->RequestType)
    {
        case NdisRequestQueryInformation:
        case NdisRequestQueryStatistics:
            return RtwQueryOid(Adapter, OidRequest);

        case NdisRequestSetInformation:
            return RtwSetOid(Adapter, OidRequest);

        case NdisRequestMethod:
            return RtwMethodOid(Adapter, OidRequest);

        default:
            return NDIS_STATUS_NOT_SUPPORTED;
    }
}

VOID
NTAPI
RtwMiniportCancelOidRequest(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ PVOID RequestId)
{
    UNREFERENCED_PARAMETER(MiniportAdapterContext);
    UNREFERENCED_PARAMETER(RequestId);
}
