/* Gia tri mac dinh cua FollowMeSettings. defaults.inc duoc build.sh trich tu file do uavobjgenerator sinh ra. */
#include "stub.h"
#include <followmesettings.h>
void loadDefaults(FollowMeSettingsData *out)
{
    FollowMeSettingsData data;

    memset(&data, 0, sizeof data);
#include "defaults.inc"
    *out = data;
}
