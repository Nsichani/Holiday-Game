#!/bin/bash
# Convert a successful Quartus fit without accessing hardware.
set -euo pipefail

project=${1:?Usage: package_candidate.sh QUARTUS_PROJECT NEW_OUTPUT_DIR}
output=${2:?Usage: package_candidate.sh QUARTUS_PROJECT NEW_OUTPUT_DIR}
reports="$project/output_files"
revision=DE10_NANO_SOC_FB
grep -q 'Flow Status.*Successful' "$reports/$revision.flow.rpt"
mkdir "$output"
printf 'bitstream_compression=on\n' > "$output/compression.txt"
"${QUARTUS_CPF:-quartus_cpf}" -c -o "$output/compression.txt"     "$reports/$revision.sof" "$output/batch-render-candidate.rbf"
for report in fit.summary map.summary sta.summary flow.rpt; do
    cp "$reports/$revision.$report" "$output/"
done
(
    cd "$output"
    sha256sum batch-render-candidate.rbf > SHA256SUMS
    python3 - <<'PY'
from pathlib import Path
import zlib
data = Path("batch-render-candidate.rbf").read_bytes()
print(f"length={len(data)} hex=0x{len(data):x} crc32={zlib.crc32(data):08x}")
PY
) | tee "$output/uart-image-check.txt"
