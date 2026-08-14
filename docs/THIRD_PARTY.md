# Third-Party Attribution and Provenance

The project builds the following vendored dependencies from `third_party`. Their licences apply to their respective code independently of the project. Version values below are those exposed by the copied source, not proof of an upstream commit.

| Dependency | Locally verifiable identity | Licence evidence | Role |
|---|---|---|---|
| fmt 10.1.1 | `FMT_VERSION=100101` in `third_party/fmt/include/fmt/core.h`; snapshot hash below | `third_party/fmt/LICENSE.rst` (MIT) | Formatting and console output |
| GLM 0.9.9.7 | `GLM_VERSION_MESSAGE` in `third_party/glm/glm/detail/setup.hpp`; snapshot hash below | Upstream dual MIT / Happy Bunny terms; this copy is missing `copying.txt` | Vectors and matrices |
| Dear ImGui 1.90.6 WIP | `IMGUI_VERSION` in `third_party/imgui/imgui.h`; snapshot hash below | MIT terms and copyright are referenced in `imgui.cpp`; the referenced `LICENSE.txt` is missing from this copy | Runtime controls and statistics |
| SDL 2.28.4 | version macros in `third_party/SDL/include/SDL_version.h`; snapshot hash below | `third_party/SDL/LICENSE.txt` (zlib) | Window and input integration |
| vk-bootstrap, unidentified source snapshot | No reliable version/commit macro; `VkBootstrap.h` snapshot hash below | Complete MIT grant and copyright are embedded at the top of `VkBootstrap.h`; standalone licence file is missing | Vulkan instance/device bootstrap |
| Vulkan Memory Allocator 3.1.0-development | Version banner in `third_party/vma/vk_mem_alloc.h`; snapshot hash below | Complete MIT grant and copyright are embedded at the top of the header; standalone licence file is missing | Vulkan allocation management |

`THIRD_PARTY_SNAPSHOT_SHA256.txt` records SHA-256 identifiers for the exact local
headers used for these findings. A hash identifies this copied source but does not
prove its upstream release or provenance.

## Submission checklist

Before redistribution or final submission:

1. Record the exact upstream release or commit from the original acquisition
   record where possible. Do not infer a commit from the snapshot hash.
2. Restore the upstream licence/copyright files for GLM, Dear ImGui, vk-bootstrap,
   and VMA from the matching verified releases before redistribution.
3. Preserve existing copyright and licence headers.
4. Add a project-level licence only after confirming the intended redistribution terms.
5. State clearly which code is original project work and which portions derive from tutorials or upstream examples.

The supplied source copy did not contain usable historical Git metadata, so
dependency commit identities cannot be reconstructed reliably from project
history. The version macros and hashes make the current artifact auditable, but
they do not close provenance. Identify the original acquisition source or replace
each directory with a documented release; never guess a commit.
