/* SPDX-License-Identifier: Apache-2.0 */
/*
 * The OEMCrypto v15 ABI of the Exynos 9820 Widevine trusted app, as the
 * Widevine CDM's dynamic adapter calls it: entry points are looked up by
 * their _oeccNN names. Declarations written from the stock S10 library's
 * export table and argument use.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint32_t OEMCrypto_SESSION;
typedef uint32_t OEMCryptoResult;

enum {
	OEMCrypto_SUCCESS = 0,
	OEMCrypto_ERROR_INIT_FAILED = 1,
	OEMCrypto_ERROR_TERMINATE_FAILED = 2,
	OEMCrypto_ERROR_OPEN_FAILURE = 3,
	OEMCrypto_ERROR_CLOSE_FAILURE = 4,
	OEMCrypto_ERROR_ENTER_SECURE_PLAYBACK_FAILED = 5,
	OEMCrypto_ERROR_EXIT_SECURE_PLAYBACK_FAILED = 6,
	OEMCrypto_ERROR_SHORT_BUFFER = 7,
	OEMCrypto_ERROR_NO_DEVICE_KEY = 8,
	OEMCrypto_ERROR_NO_ASSET_KEY = 9,
	OEMCrypto_ERROR_KEYBOX_INVALID = 10,
	OEMCrypto_ERROR_NO_KEYDATA = 11,
	OEMCrypto_ERROR_NO_CW = 12,
	OEMCrypto_ERROR_DECRYPT_FAILED = 13,
	OEMCrypto_ERROR_WRITE_KEYBOX = 14,
	OEMCrypto_ERROR_WRAP_KEYBOX = 15,
	OEMCrypto_ERROR_BAD_MAGIC = 16,
	OEMCrypto_ERROR_BAD_CRC = 17,
	OEMCrypto_ERROR_NO_DEVICEID = 18,
	OEMCrypto_ERROR_RNG_FAILED = 19,
	OEMCrypto_ERROR_RNG_NOT_SUPPORTED = 20,
	OEMCrypto_ERROR_SETUP = 21,
	OEMCrypto_ERROR_OPEN_SESSION_FAILED = 22,
	OEMCrypto_ERROR_CLOSE_SESSION_FAILED = 23,
	OEMCrypto_ERROR_INVALID_SESSION = 24,
	OEMCrypto_ERROR_NOT_IMPLEMENTED = 25,
	OEMCrypto_ERROR_NO_CONTENT_KEY = 26,
	OEMCrypto_ERROR_CONTROL_INVALID = 27,
	OEMCrypto_ERROR_UNKNOWN_FAILURE = 28,
	OEMCrypto_ERROR_INVALID_CONTEXT = 29,
	OEMCrypto_ERROR_SIGNATURE_FAILURE = 30,
	OEMCrypto_ERROR_TOO_MANY_SESSIONS = 31,
	OEMCrypto_ERROR_INVALID_NONCE = 32,
	OEMCrypto_ERROR_TOO_MANY_KEYS = 33,
	OEMCrypto_ERROR_DEVICE_NOT_RSA_PROVISIONED = 34,
	OEMCrypto_ERROR_INVALID_RSA_KEY = 35,
	OEMCrypto_ERROR_KEY_EXPIRED = 36,
	OEMCrypto_ERROR_INSUFFICIENT_RESOURCES = 37,
	OEMCrypto_ERROR_INSUFFICIENT_HDCP = 38,
	OEMCrypto_ERROR_BUFFER_TOO_LARGE = 39,
	OEMCrypto_WARNING_GENERATION_SKEW = 40,
	OEMCrypto_ERROR_GENERATION_SKEW = 41,
	OEMCrypto_LOCAL_DISPLAY_ONLY = 42,
	OEMCrypto_ERROR_ANALOG_OUTPUT = 43,
	OEMCrypto_ERROR_WRONG_PST = 44,
	OEMCrypto_ERROR_WRONG_KEYS = 45,
	OEMCrypto_ERROR_MISSING_MASTER = 46,
	OEMCrypto_ERROR_LICENSE_INACTIVE = 47,
	OEMCrypto_ERROR_ENTRY_NEEDS_UPDATE = 48,
	OEMCrypto_ERROR_ENTRY_IN_USE = 49,
	OEMCrypto_ERROR_USAGE_TABLE_UNRECOVERABLE = 50,
	OEMCrypto_KEY_NOT_LOADED = 51,
	OEMCrypto_KEY_NOT_ENTITLED = 52,
	OEMCrypto_ERROR_BAD_HASH = 53,
	OEMCrypto_ERROR_OUTPUT_TOO_LARGE = 54,
	OEMCrypto_ERROR_SESSION_LOST_STATE = 55,
	OEMCrypto_ERROR_SYSTEM_INVALIDATED = 56,
};

typedef enum { OEMCrypto_BufferType_Clear, OEMCrypto_BufferType_Secure,
	       OEMCrypto_BufferType_Direct } OEMCryptoBufferType;

typedef struct {
	OEMCryptoBufferType type;
	union {
		struct { uint8_t *address; size_t max_length; } clear;
		struct { void *handle; size_t max_length; size_t offset; } secure;
		struct { bool is_video; } direct;
	} buffer;
} OEMCrypto_DestBufferDesc;

typedef enum { OEMCrypto_CipherMode_CTR, OEMCrypto_CipherMode_CBC } OEMCryptoCipherMode;
typedef enum { OEMCrypto_ContentLicense = 0, OEMCrypto_EntitlementLicense = 1 } OEMCrypto_LicenseType;

typedef struct { size_t offset; size_t length; } OEMCrypto_Substring;

typedef struct {
	OEMCrypto_Substring key_id;
	OEMCrypto_Substring key_data_iv;
	OEMCrypto_Substring key_data;
	OEMCrypto_Substring key_control_iv;
	OEMCrypto_Substring key_control;
} OEMCrypto_KeyObject;

typedef struct {
	OEMCrypto_Substring entitlement_key_id;
	OEMCrypto_Substring content_key_id;
	OEMCrypto_Substring content_key_data_iv;
	OEMCrypto_Substring content_key_data;
} OEMCrypto_EntitledContentKeyObject;

typedef struct {
	OEMCrypto_Substring key_id;
	OEMCrypto_Substring key_control_iv;
	OEMCrypto_Substring key_control;
} OEMCrypto_KeyRefreshObject;

typedef enum { OEMCrypto_AES_CBC_128_NO_PADDING = 0, OEMCrypto_HMAC_SHA256 = 1 } OEMCrypto_Algorithm;

#define OEMCrypto_FirstSubsample 1
#define OEMCrypto_LastSubsample 2

typedef struct { size_t encrypt; size_t skip; size_t offset; } OEMCrypto_CENCEncryptPatternDesc;

typedef enum { kUnused = 0, kActive = 1, kInactive = 2, kInactiveUsed = 3,
	       kInactiveUnused = 4 } OEMCrypto_Usage_Entry_Status;

typedef enum { HDCP_NONE = 0, HDCP_V1 = 1, HDCP_V2 = 2, HDCP_V2_1 = 3, HDCP_V2_2 = 4,
	       HDCP_V2_3 = 5, HDCP_NO_DIGITAL_OUTPUT = 0xff } OEMCrypto_HDCP_Capability;

typedef enum { OEMCrypto_ProvisioningError = 0, OEMCrypto_DrmCertificate = 1,
	       OEMCrypto_Keybox = 2, OEMCrypto_OEMCertificate = 3 } OEMCrypto_ProvisioningMethod;

typedef uint8_t RSA_Padding_Scheme;

#define OEMC_EXPORT __attribute__((visibility("default")))

/* OEMCrypto_Initialize */
OEMC_EXPORT OEMCryptoResult _oecc01(void);
/* OEMCrypto_Terminate */
OEMC_EXPORT OEMCryptoResult _oecc02(void);
/* OEMCrypto_InstallKeyboxOrOEMCert */
OEMC_EXPORT OEMCryptoResult _oecc03(const uint8_t* rot, size_t rotLength);
/* OEMCrypto_GetKeyData */
OEMC_EXPORT OEMCryptoResult _oecc04(uint8_t* keyData, size_t* keyDataLength);
/* OEMCrypto_IsKeyboxOrOEMCertValid */
OEMC_EXPORT OEMCryptoResult _oecc05(void);
/* OEMCrypto_GetRandom */
OEMC_EXPORT OEMCryptoResult _oecc06(uint8_t* randomData, size_t dataLength);
/* OEMCrypto_GetDeviceID */
OEMC_EXPORT OEMCryptoResult _oecc07(uint8_t* deviceID, size_t* idLength);
/* OEMCrypto_WrapKeyboxOrOEMCert */
OEMC_EXPORT OEMCryptoResult _oecc08(const uint8_t* rot, size_t rotLength, uint8_t* wrappedRot, size_t* wrappedRotLength, const uint8_t* transportKey, size_t transportKeyLength);
/* OEMCrypto_OpenSession */
OEMC_EXPORT OEMCryptoResult _oecc09(OEMCrypto_SESSION* session);
/* OEMCrypto_CloseSession */
OEMC_EXPORT OEMCryptoResult _oecc10(OEMCrypto_SESSION session);
/* OEMCrypto_GenerateDerivedKeys */
OEMC_EXPORT OEMCryptoResult _oecc12(OEMCrypto_SESSION session, const uint8_t* mac_key_context, uint32_t mac_key_context_length, const uint8_t* enc_key_context, uint32_t enc_key_context_length);
/* OEMCrypto_GenerateSignature */
OEMC_EXPORT OEMCryptoResult _oecc13(OEMCrypto_SESSION session, const uint8_t* message, size_t message_length, uint8_t* signature, size_t* signature_length);
/* OEMCrypto_GenerateNonce */
OEMC_EXPORT OEMCryptoResult _oecc14(OEMCrypto_SESSION session, uint32_t* nonce);
/* OEMCrypto_RewrapDeviceRSAKey */
OEMC_EXPORT OEMCryptoResult _oecc18(OEMCrypto_SESSION session, const uint8_t* message, size_t message_length, const uint8_t* signature, size_t signature_length, const uint32_t* unaligned_nonce, const uint8_t* enc_rsa_key, size_t enc_rsa_key_length, const uint8_t* enc_rsa_key_iv, uint8_t* wrapped_rsa_key, size_t* wrapped_rsa_key_length);
/* OEMCrypto_LoadDeviceRSAKey */
OEMC_EXPORT OEMCryptoResult _oecc19(OEMCrypto_SESSION session, const uint8_t* wrapped_rsa_key, size_t wrapped_rsa_key_length);
/* OEMCrypto_DeriveKeysFromSessionKey */
OEMC_EXPORT OEMCryptoResult _oecc21(OEMCrypto_SESSION session, const uint8_t* enc_session_key, size_t enc_session_key_length, const uint8_t* mac_key_context, size_t mac_key_context_length, const uint8_t* enc_key_context, size_t enc_key_context_length);
/* OEMCrypto_APIVersion */
OEMC_EXPORT uint32_t _oecc22(void);
/* OEMCrypto_SecurityLevel */
OEMC_EXPORT const char* _oecc23(void);
/* OEMCrypto_Generic_Encrypt */
OEMC_EXPORT OEMCryptoResult _oecc24(OEMCrypto_SESSION session, const uint8_t* in_buffer, size_t buffer_length, const uint8_t* iv, OEMCrypto_Algorithm algorithm, uint8_t* out_buffer);
/* OEMCrypto_Generic_Decrypt */
OEMC_EXPORT OEMCryptoResult _oecc25(OEMCrypto_SESSION session, const uint8_t* in_buffer, size_t buffer_length, const uint8_t* iv, OEMCrypto_Algorithm algorithm, uint8_t* out_buffer);
/* OEMCrypto_Generic_Sign */
OEMC_EXPORT OEMCryptoResult _oecc26(OEMCrypto_SESSION session, const uint8_t* in_buffer, size_t buffer_length, OEMCrypto_Algorithm algorithm, uint8_t* signature, size_t* signature_length);
/* OEMCrypto_Generic_Verify */
OEMC_EXPORT OEMCryptoResult _oecc27(OEMCrypto_SESSION session, const uint8_t* in_buffer, size_t buffer_length, OEMCrypto_Algorithm algorithm, const uint8_t* signature, size_t signature_length);
/* OEMCrypto_SupportsUsageTable */
OEMC_EXPORT bool _oecc29(void);
/* OEMCrypto_ReportUsage */
OEMC_EXPORT OEMCryptoResult _oecc32(OEMCrypto_SESSION session, const uint8_t* pst, size_t pst_length, uint8_t* buffer, size_t* buffer_length);
/* OEMCrypto_DeleteOldUsageTable */
OEMC_EXPORT OEMCryptoResult _oecc34(void);
/* OEMCrypto_GenerateRSASignature */
OEMC_EXPORT OEMCryptoResult _oecc36(OEMCrypto_SESSION session, const uint8_t* message, size_t message_length, uint8_t* signature, size_t* signature_length, RSA_Padding_Scheme padding_scheme);
/* OEMCrypto_GetMaxNumberOfSessions */
OEMC_EXPORT OEMCryptoResult _oecc37(size_t* max);
/* OEMCrypto_GetNumberOfOpenSessions */
OEMC_EXPORT OEMCryptoResult _oecc38(size_t* count);
/* OEMCrypto_IsAntiRollbackHwPresent */
OEMC_EXPORT bool _oecc39(void);
/* OEMCrypto_QueryKeyControl */
OEMC_EXPORT OEMCryptoResult _oecc41(OEMCrypto_SESSION session, const uint8_t* content_key_id, size_t content_key_id_length, uint8_t* key_control_block, size_t* key_control_block_length);
/* OEMCrypto_GetHDCPCapability */
OEMC_EXPORT OEMCryptoResult _oecc44(OEMCrypto_HDCP_Capability* current, OEMCrypto_HDCP_Capability* maximum);
/* OEMCrypto_LoadTestRSAKey */
OEMC_EXPORT OEMCryptoResult _oecc45(void);
/* OEMCrypto_Security_Patch_Level */
OEMC_EXPORT uint8_t _oecc46(void);
/* OEMCrypto_DecryptCENC */
OEMC_EXPORT OEMCryptoResult _oecc48(OEMCrypto_SESSION session, const uint8_t* data_addr, size_t data_length, bool is_encrypted, const uint8_t* iv, size_t block_offset, OEMCrypto_DestBufferDesc* out_buffer, const OEMCrypto_CENCEncryptPatternDesc* pattern, uint8_t subsample_flags);
/* OEMCrypto_GetProvisioningMethod */
OEMC_EXPORT OEMCrypto_ProvisioningMethod _oecc49(void);
/* OEMCrypto_GetOEMPublicCertificate */
OEMC_EXPORT OEMCryptoResult _oecc50(OEMCrypto_SESSION session, uint8_t* public_cert, size_t* public_cert_length);
/* OEMCrypto_RewrapDeviceRSAKey30 */
OEMC_EXPORT OEMCryptoResult _oecc51(OEMCrypto_SESSION session, const uint32_t* unaligned_nonce, const uint8_t* encrypted_message_key, size_t encrypted_message_key_length, const uint8_t* enc_rsa_key, size_t enc_rsa_key_length, const uint8_t* enc_rsa_key_iv, uint8_t* wrapped_rsa_key, size_t* wrapped_rsa_key_length);
/* OEMCrypto_SupportedCertificates */
OEMC_EXPORT uint32_t _oecc52(void);
/* OEMCrypto_IsSRMUpdateSupported */
OEMC_EXPORT bool _oecc53(void);
/* OEMCrypto_GetCurrentSRMVersion */
OEMC_EXPORT OEMCryptoResult _oecc54(uint16_t* version);
/* OEMCrypto_LoadSRM */
OEMC_EXPORT OEMCryptoResult _oecc55(const uint8_t* buffer, size_t buffer_length);
/* OEMCrypto_RemoveSRM */
OEMC_EXPORT OEMCryptoResult _oecc57(void);
/* OEMCrypto_CreateUsageTableHeader */
OEMC_EXPORT OEMCryptoResult _oecc61(uint8_t* header_buffer, size_t* header_buffer_length);
/* OEMCrypto_LoadUsageTableHeader */
OEMC_EXPORT OEMCryptoResult _oecc62(const uint8_t* buffer, size_t buffer_length);
/* OEMCrypto_CreateNewUsageEntry */
OEMC_EXPORT OEMCryptoResult _oecc63(OEMCrypto_SESSION session, uint32_t* usage_entry_number);
/* OEMCrypto_LoadUsageEntry */
OEMC_EXPORT OEMCryptoResult _oecc64(OEMCrypto_SESSION session, uint32_t usage_entry_number, const uint8_t* buffer, size_t buffer_length);
/* OEMCrypto_UpdateUsageEntry */
OEMC_EXPORT OEMCryptoResult _oecc65(OEMCrypto_SESSION session, uint8_t* header_buffer, size_t* header_buffer_length, uint8_t* entry_buffer, size_t* entry_buffer_length);
/* OEMCrypto_DeactivateUsageEntry */
OEMC_EXPORT OEMCryptoResult _oecc66(OEMCrypto_SESSION session, const uint8_t* pst, size_t pst_length);
/* OEMCrypto_ShrinkUsageTableHeader */
OEMC_EXPORT OEMCryptoResult _oecc67(uint32_t new_entry_count, uint8_t* header_buffer, size_t* header_buffer_length);
/* OEMCrypto_MoveEntry */
OEMC_EXPORT OEMCryptoResult _oecc68(OEMCrypto_SESSION session, uint32_t new_index);
/* OEMCrypto_CopyOldUsageEntry */
OEMC_EXPORT OEMCryptoResult _oecc69(OEMCrypto_SESSION session, const uint8_t* pst, size_t pst_length);
/* OEMCrypto_CreateOldUsageEntry */
OEMC_EXPORT OEMCryptoResult _oecc70(uint64_t time_since_license_received, uint64_t time_since_first_decrypt, uint64_t time_since_last_decrypt, OEMCrypto_Usage_Entry_Status status, uint8_t *server_mac_key, uint8_t *client_mac_key, const uint8_t* pst, size_t pst_length);
/* OEMCrypto_GetAnalogOutputFlags */
OEMC_EXPORT uint32_t _oecc71(void);
/* OEMCrypto_LoadTestKeybox */
OEMC_EXPORT OEMCryptoResult _oecc78(const uint8_t* buffer, size_t length);
/* OEMCrypto_SelectKey */
OEMC_EXPORT OEMCryptoResult _oecc81(OEMCrypto_SESSION session, const uint8_t* content_key_id, size_t content_key_id_length, OEMCryptoCipherMode cipher_mode);
/* OEMCrypto_LoadKeys */
OEMC_EXPORT OEMCryptoResult _oecc83(OEMCrypto_SESSION session, const uint8_t* message, size_t message_length, const uint8_t* signature, size_t signature_length, OEMCrypto_Substring enc_mac_keys_iv, OEMCrypto_Substring enc_mac_keys, size_t num_keys, const OEMCrypto_KeyObject* key_array, OEMCrypto_Substring pst, OEMCrypto_Substring srm_restriction_data, OEMCrypto_LicenseType license_type);
/* OEMCrypto_ResourceRatingTier */
OEMC_EXPORT uint32_t _oecc85(void);
/* OEMCrypto_SupportsDecryptHash */
OEMC_EXPORT uint32_t _oecc86(void);
/* OEMCrypto_SetDecryptHash */
OEMC_EXPORT OEMCryptoResult _oecc88(OEMCrypto_SESSION session, uint32_t frame_number, const uint8_t* hash, size_t hash_length);
/* OEMCrypto_GetHashErrorCode */
OEMC_EXPORT OEMCryptoResult _oecc89(OEMCrypto_SESSION session, uint32_t* failed_frame_number);
/* OEMCrypto_BuildInformation */
OEMC_EXPORT const char* _oecc90(void);
/* OEMCrypto_RefreshKeys */
OEMC_EXPORT OEMCryptoResult _oecc91(OEMCrypto_SESSION session, const uint8_t* message, size_t message_length, const uint8_t* signature, size_t signature_length, size_t num_keys, const OEMCrypto_KeyRefreshObject* key_array);
/* OEMCrypto_LoadEntitledContentKeys */
OEMC_EXPORT OEMCryptoResult _oecc92(OEMCrypto_SESSION session, const uint8_t* message, size_t message_length, size_t num_keys, const OEMCrypto_EntitledContentKeyObject* key_array);
/* OEMCrypto_CopyBuffer */
OEMC_EXPORT OEMCryptoResult _oecc93(OEMCrypto_SESSION session, const uint8_t* data_addr, size_t data_length, OEMCrypto_DestBufferDesc* out_buffer, uint8_t subsample_flags);
/* Pre-v13 usage table calls the stock library still exports. */
OEMC_EXPORT OEMCryptoResult _oecc30(void);
OEMC_EXPORT OEMCryptoResult _oecc33(OEMCrypto_SESSION session, const uint8_t *pst,
				    size_t pst_length, const uint8_t *message,
				    size_t message_length, const uint8_t *signature,
				    size_t signature_length);
OEMC_EXPORT OEMCryptoResult _oecc43(const uint8_t *pst, size_t pst_length);
