#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: 2024 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

import struct

from extract_utils.fixups_blob import (
    blob_fixup,
    blob_fixups_user_type,
)
from extract_utils.fixups_lib import (
    lib_fixup_vendorcompat,
    lib_fixups_user_type,
    libs_proto_3_9_1,
)
from extract_utils.main import (
    ExtractUtils,
    ExtractUtilsModule,
)

namespace_imports = [
    'device/samsung/exynos9820-common',
    'hardware/samsung',
    'hardware/samsung_slsi-linaro/graphics',
]

# The Exynos M4 cores lack FEAT_LRCPC, so LDAPR{,H,B} raise SIGILL there.
# LDAR is a stricter acquire load with identical operands and size, so it
# is a safe drop-in replacement. Maps LDAPR (mask 0xfffffc00) -> LDAR.
LDAPR_TO_LDAR = {
    0xF8BFC000: 0xC8DFFC00,
    0xB8BFC000: 0x88DFFC00,
    0x78BFC000: 0x48DFFC00,
    0x38BFC000: 0x08DFFC00,
}


def ldapr_to_ldar_impl(ctx, file, file_path: str, *args, **kwargs):
    with open(file_path, 'rb+') as f:
        data = bytearray(f.read())

        if data[:4] != b'\x7fELF' or data[4] != 2 or data[5] != 1:
            raise ValueError(f'{file_path}: not a 64-bit little-endian ELF')

        e_shoff, = struct.unpack_from('<Q', data, 0x28)
        e_shentsize, e_shnum = struct.unpack_from('<HH', data, 0x3A)

        count = 0
        for i in range(e_shnum):
            sh_type, sh_flags, _, sh_offset, sh_size = struct.unpack_from(
                '<IQQQQ', data, e_shoff + i * e_shentsize + 4
            )
            # SHT_PROGBITS (1) with SHF_EXECINSTR (0x4) only
            if sh_type != 1 or not sh_flags & 0x4:
                continue
            for off in range(sh_offset, sh_offset + sh_size - 3, 4):
                insn, = struct.unpack_from('<I', data, off)
                new = LDAPR_TO_LDAR.get(insn & 0xFFFFFC00)
                if new is not None:
                    struct.pack_into('<I', data, off, new | (insn & 0x3FF))
                    count += 1

        f.seek(0)
        f.write(data)

    print(f'ldapr_to_ldar: patched {count} instruction(s) in {file_path}')


def ldapr_to_ldar() -> blob_fixup:
    return blob_fixup().call(ldapr_to_ldar_impl, need_tmp_dir=False)


# The A55 libsec-ril no longer parses the two notifications the Exynos 9820
# modem firmware (G97xFXXU*, N97xFXXU*) still uses to report the ICCID: the
# ICCID notification (SIM IPC sub-command 0x0c) and the SIM info (0x13). It
# expects the ICCID inside the newer slot status message (0x17) that this
# firmware never sends, so CardStatus.iccid stays empty, GET_SLOT_STATUS fails
# and telephony never activates the subscription (no SIM, no signal, no data).
#
# The patch restores what the A14 libsec-ril did, using the A55's own routines:
#   - IpcProtocol41Sim::GetRxData is hooked to turn 0x0c / 0x13 into a SimICCID
#     object and publish it on the unused registrant 0xc8
#   - SimManager::Initialize also registers SimManager for 0xc8 (event 0x154)
#   - SimManager::HandleEvent hooks event 0x154 into SimManager::OnSimICCID,
#     which the A55 still has but never calls
# The new code lives in the zero padding behind .text, which is still part of
# the executable mapping. See blob-patches/libsec-ril-iccid.S for the source.
# (file offset == virtual address, expected bytes, replacement bytes)
SEC_RIL_ICCID_PATCH = (
    (
        0x3f9e80,
        '410100b4',
        (
            '90ef0414'
        ),
    ),
    (
        0x334cd0,
        'fd7bbea9',
        (
            '2a040814'
        ),
    ),
    (
        0x3266f0,
        'a4fa0794',
        (
            'af3d0894'
        ),
    ),
    (
        0x535cc0,
        None,
        (
            '410000b57910fb17281440391f310071600100541f4d0071400000546a10fb17'
            '281840391f0d00714104005429a44039090400342aa800910600001428184039'
            '1f0d007161030054291c40392a200091fd7bbda9fd030091f44f01a9f51300f9'
            'f303092af4030aaa08198052880000b900278052f3b9ff97f50300aae103132a'
            'e20314aa93f0ff97e00314aae103132aa2e20091a3d2009192f0ff97e00315aa'
            'f51340f9f44f41a9fd7bc3a8c0035fd6e0031faac0035fd6294c40b93f510571'
            '21010054fd7bbfa9fd030091222840f9013c40b967d2f79720008052fd7bc1a8'
            'c0035fd6fd7bbea9cbfbf717fd7bbda9fd030091e00701a9e20f02a901198052'
            '832a8052efbcff97e00741a9e20f42a9fd7bc3a8ebbcff17'
        ),
    ),
)


def sec_ril_iccid_impl(ctx, file, file_path: str, *args, **kwargs):
    with open(file_path, 'rb+') as f:
        data = bytearray(f.read())

        for offset, old, new in SEC_RIL_ICCID_PATCH:
            new = bytes.fromhex(''.join(new))
            old = bytes(len(new)) if old is None else bytes.fromhex(old)
            if data[offset:offset + len(new)] != old:
                raise ValueError(
                    f'{file_path}: unexpected bytes at {offset:#x}, '
                    'not the A556EXXSJEZK2 libsec-ril'
                )
            data[offset:offset + len(new)] = new

        f.seek(0)
        f.write(data)

    print(f'sec_ril_iccid: patched {file_path}')


# libsec-ril reports the SMSC as "<digits>",145. Telephony picks the type of
# address from a leading '+' and ignores the 145, so it hands the SMSC back as
# an unknown (0x81) instead of an international (0x91) number and the network
# rejects every outgoing SMS, over IMS as well as CS. Report +<digits>,145.
# The value must not be blanked, as was done before ImsStack: it needs the SMSC.
SEC_RIL_SMSC_FORMAT = (b'\0"%s",%d\0', b'\0+%s,%d\0\0')


def sec_ril_smsc_impl(ctx, file, file_path: str, *args, **kwargs):
    old, new = SEC_RIL_SMSC_FORMAT

    with open(file_path, 'rb+') as f:
        data = f.read()

        if data.count(old) != 1:
            raise ValueError(f'{file_path}: SMSC format string not found')

        f.seek(0)
        f.write(data.replace(old, new))

    print(f'sec_ril_smsc: patched {file_path}')



def lib_fixup_vendor_suffix(lib: str, partition: str, *args, **kwargs):
    return f'{lib}_{partition}' if partition == 'vendor' else None

lib_fixups: lib_fixups_user_type = {
    libs_proto_3_9_1: lib_fixup_vendorcompat,
    'libuuid': lib_fixup_vendor_suffix,
} # fmt: skip

blob_fixups: blob_fixups_user_type = {
    # Samsung RIL stack (a55). The A55 blobs are tuned for Cortex-A55 and use
    # LDAPR, which the Exynos M4 cores lack, so those blobs need the LDAR fixup.
    (
        'vendor/bin/hw/rild',
        'vendor/lib64/libril_sem.so',
        'vendor/lib64/libsemnativecarrierfeature.so',
        'vendor/lib64/vendor.samsung.hardware.radio.bridge-V1-ndk.so',
        'vendor/lib64/vendor.samsung.hardware.radio.channel-V1-ndk.so',
        'vendor/lib64/vendor.samsung.hardware.radio.data-V1-ndk.so',
        'vendor/lib64/vendor.samsung.hardware.radio.messaging-V1-ndk.so',
        'vendor/lib64/vendor.samsung.hardware.radio.network-V1-ndk.so',
        'vendor/lib64/vendor.samsung.hardware.radio.sim-V1-ndk.so',
    ): ldapr_to_ldar(),
    # LDAR plus the ICCID notification support the old modem firmware needs, and
    # the '+' Telephony needs on the SMSC.
    'vendor/lib64/libsec-ril.so': ldapr_to_ldar()
        .call(sec_ril_iccid_impl, need_tmp_dir=False)
        .call(sec_ril_smsc_impl, need_tmp_dir=False),
    # exynos9820 specifics: rild needs SYS_ADMIN and has to bring the cbd
    # daemons back when it restarts. Stay a plain service (no apex update).
    'vendor/etc/init/vendor.samsung.rild.rc': blob_fixup()
        .regex_replace(r'NET_RAW CHOWN SYS_TIME', 'NET_RAW SYS_ADMIN CHOWN SYS_TIME')
        .regex_replace(
            r'(    onrestart restart DIAG-daemon\n)',
            r'\1    onrestart restart cpboot-daemon\n    onrestart restart cpboot-daemon5g\n',
        )
        .regex_replace(r'\n    updatable', ''),
    'vendor/etc/libnfc-nci.conf': blob_fixup()
        .regex_replace('/data/nfc', '/data/vendor/nfc'),
    'vendor/lib64/libssl-tm.so': blob_fixup()
        .replace_needed('libcrypto.so', 'libcrypto-tm.so'),
    'vendor/lib64/libsensorlistener.so': blob_fixup()
        .add_needed('libshim_sensorndkbridge.so'),
    (
        'vendor/lib64/libkeymaster_helper.so',
        'vendor/lib64/libskeymaster4device.so',
    ): blob_fixup()
        .replace_needed('libcrypto.so', 'libcrypto-tm.so')
        .add_needed('libshim_crypto.so'),
    (
        'vendor/lib/sensors.grip.so',
        'vendor/lib64/sensors.grip.so',
    ): blob_fixup()
        .add_needed('libutils-v32.so')
        .binary_regex_replace(b'_ZN7android6Thread3runEPKcim', b'_ZN7utils326Thread3runEPKcim'),
}  # fmt: skip

module = ExtractUtilsModule(
    'exynos9820-common',
    'samsung',
    namespace_imports=namespace_imports,
    blob_fixups=blob_fixups,
    lib_fixups=lib_fixups,
)

if __name__ == '__main__':
    utils = ExtractUtils.device(module)
    utils.run()
