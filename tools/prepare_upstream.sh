#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VENDOR="${ROOT}/.vendor/np-fake-signin"

if [ ! -d "${VENDOR}/template" ]; then
  rm -rf "${ROOT}/.vendor"
  mkdir -p "${ROOT}/.vendor"
  git clone --depth 1 --branch 1.1 https://github.com/earthonion/np-fake-signin.git "${VENDOR}"
fi

# Upstream gen_dat/patch_dat_files.py ships with a zeroed placeholder HMAC_KEY;
# patch in the real SceShellCore key so output/auth.dat is validly signed.
sed -i 's/00000000000000000000000000000000/28632FA96CCC595E201F20CD77A18445/g' \
  "${VENDOR}/gen_dat/patch_dat_files.py"

mkdir -p "${ROOT}/include/generated" "${ROOT}/output"

# Generate headers from upstream template dat files
python3 "${VENDOR}/gen_dat/patch_dat_files.py" patch \
  "${VENDOR}/template" "${ROOT}/output" "${NP_USER:-User1}"

# Sanity-check auth.dat HMAC is NOT the bogus all-zero-key digest
if grep -q '2009AD1EE412F194A88B70603115A911' "${ROOT}/output/auth.dat"; then
  echo "ERROR: auth.dat was signed with zeroed HMAC key!" >&2
  exit 1
fi

cd "${ROOT}/output"
xxd -i auth.dat > "${ROOT}/include/generated/auth_dat.h"
xxd -i config.dat > "${ROOT}/include/generated/config_dat.h"

grep -q 'unsigned char auth_dat\[' "${ROOT}/include/generated/auth_dat.h"
grep -q 'unsigned char config_dat\[' "${ROOT}/include/generated/config_dat.h"
