# Android tree: smallest realistic input (updated 2026-12-27 night)

Measured on this workstation tonight: 137 GB free of 150 GB,
7.8 GB RAM total (about 3.1 GB available while building), 4 cores.
The kernel tree plus build output already take about 5.6 GB.

What a full tree costs, from current published figures: AOSP
source alone is quoted at 250 GB minimum / 400 GB with one build
output, and a full checkout downloads roughly 100 GB of git data.
Older LineageOS device builds were measured by their builders at
about 187 GB for source plus output, aiming at 250 GB free.
Partial clone (`--partial-clone --clone-filter=blob:limit=10M`)
and shallow sync (`--depth=1`, `repo sync -c`) cut the download
and the history, and Google's own rollout measured about a 30%
disk saving from the blob-size filter — useful, but 30% off a
250-400 GB requirement still does not fit in 137 GB, and the
build output directory is not shrunk by clone tricks at all.
RAM is the second wall: 16 GB+ is the working figure for a full
build; 7.8 GB total means heavy swapping and multi-day builds
on 4 cores even if the disk fit.

Smallest realistic inputs, in order:

1. Build only the HAL packages inside an existing sibling
   (SM7150 mainline-pattern) build environment, if one becomes
   reachable. No local tree at all; our device folder and HAL
   skeletons are the input.
2. A shallow, partial, current-branch-only sync of the sibling
   mainline manifest on bigger storage (a 512 GB volume leaves
   room for source, output and ccache), with our device folder
   added. This is the first option that makes a full local
   Android build honest.
3. Locally, today: keep HALs as skeletons with measured values,
   keep the kernel config Android-complete, and do not start a
   sync that cannot finish — a half-synced tree proves nothing
   and eats the disk the kernel work needs.

Nothing here changed tonight except the numbers being re-measured:
137 GB free, not 138, and the partial-clone saving quantified at
about 30%, which does not close the gap. The gate is storage and
RAM, named, not effort.

## Update 2026-12-28: HAL audit + sized partial route
See docs/android-hals-skeleton-audit.md. Re-measured 138 GB free.
HAL-source-only partial sync (exact project list there) estimates
36-72 GB disk total: fits disk, RAM 7.8 GB remains the wall.
Sibling-environment HAL-only build remains smallest input.
No sync started.
