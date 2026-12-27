// The version as people read it. A test build adds its own tag (-D RM_BUILD_TAG=\"test29\"), so
// it can be told from the release with the same number; the update check never sees the tag.
#pragma once
#ifdef RM_BUILD_TAG
#define RM_VERSION_SHOWN RABBITMESH_VERSION " " RM_BUILD_TAG
#else
#define RM_VERSION_SHOWN RABBITMESH_VERSION
#endif
