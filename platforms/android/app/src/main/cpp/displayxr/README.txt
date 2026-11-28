DisplayXR extension headers from DisplayXR/displayxr-runtime v2.70.6 (f80f3b7).
Source: https://github.com/DisplayXR/displayxr-runtime/tree/v2.70.6
Apache-2.0; see LICENSE. No vendor SDK or runtime is included.

OpenXR core/platform headers under openxr/ are from OpenXR-SDK release-1.1.37
(be392bf6949adeeabad5082aa79d12aacbda781f), matching the PPSSPP reference.
See openxr/LICENSE. The packaged Android loader is separately pinned to 1.1.63.
The bridge is adapted from PPSSPP stereoscopy through 399a3342b9, including
107f58c680's thread-lifetime fix. Preserve the PPSSPP copyright/license notices.
