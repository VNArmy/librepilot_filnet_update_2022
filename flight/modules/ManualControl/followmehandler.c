/**
 ******************************************************************************
 * @addtogroup OpenPilotModules OpenPilot Modules
 * @{
 * @addtogroup ManualControl
 * @brief Interpretes the control input in ManualControlCommand
 * @{
 *
 * @file       followmehandler.c
 * @author     The LibrePilot Project, http://www.librepilot.org Copyright (C) 2026.
 * @brief      FollowMe flight mode. Keeps the object reported by the vision
 *             tracker (@ref TrackingData) in the center of a fixed, forward
 *             looking camera by yawing and either climbing/descending or
 *             pitching (FollowMeSettings.ElevationControl). Roll is held level.
 *             Pilot stick input is ignored, except for the throttle when
 *             pitching with FollowMeSettings.ThrustSource = Stick.
 *
 * @see        The GNU Public License (GPL) Version 3
 *
 ******************************************************************************/
/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License
 * for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 59 Temple Place, Suite 330, Boston, MA 02111-1307 USA
 */

#include "inc/manualcontrol.h"

#ifndef PIOS_EXCLUDE_ADVANCED_FEATURES

#include <mathmisc.h>
#include <manualcontrolcommand.h>
#include <stabilizationdesired.h>
#include <attitudestate.h>
#include <positionstate.h>
#include <altitudeholdsettings.h>
#include <trackingdata.h>
#include <followmesettings.h>
#include <followmestatus.h>

// Private constants

// ALTITUDEVARIO thrust input, see stabilizationAltitudeHold(): 0.4 .. 0.6 holds
// the altitude, 0.6 .. 1.0 and 0.4 .. 0.0 command a climb/descent rate
#define VARIO_NEUTRAL      0.5f
#define VARIO_DEADBAND     0.1f
#define VARIO_SPAN         0.4f
// keep the thrust input above 0 so that CutThrustWhenZero never triggers
#define VARIO_MIN_THRUST   0.05f
#define VARIO_ITERATIONS   12
// climb rates below this hold the altitude, m/s
#define VARIO_MIN_RATE     0.001f

// shortest interval between two pictures used by the target filter, s
#define FRAME_DT_MIN       0.01f
// a new direction this far from the predicted one is another object, do not filter across it, deg
#define TARGET_JUMP        20.0f
// longest extrapolation of the target movement after the last picture was taken, s
#define PREDICT_MAX        0.5f
// attitude history, to look up the attitude at the time a picture was taken. The
// samples are at least ATT_HISTORY_MS apart, so this covers more than 1.2 s
#define ATT_HISTORY_SIZE   64
#define ATT_HISTORY_MS     19
// longest time step for moving the pitch setpoint, s
#define PITCH_DT_MAX       0.1f
// time constant for changing the rate of the pitch setpoint, so that it starts and stops without a jerk, s
#define PITCH_RATE_TAU     0.15f

// Private types
typedef struct {
    portTickType time;
    float roll;
    float pitch;
    float yaw;
} attitudeSample_t;

typedef struct {
    float    entryDown; // PositionState.Down when entering the flight mode
    uint32_t lastRxFrames; // TrackingData.RxFrames of the last processed frame
    portTickType lastFrameTime; // arrival of the last frame
    portTickType trackedTime; // arrival of the last frame that contained a usable object
    bool     targetValid; // the target direction below can be used
    uint16_t trackId; // TrackingData.TrackId of the target
    portTickType targetTime; // when the picture of the last usable frame was taken
    float    azimuth; // filtered direction to the object at targetTime, deg, same reference as AttitudeState.Yaw
    float    elevation; // deg above the horizontal plane
    float    elevationMeasured; // of the last picture, not filtered
    float    azimuthRate; // filtered movement of the object, deg/s
    float    elevationRate;
    portTickType lastRunTime; // last call of the handler
    float    pitchCmd; // pitch setpoint, deg, positive is nose up
    float    pitchCmdRate; // rate of change of the pitch setpoint, deg/s
} followMeState_t;

// Private variables
static followMeState_t fm;
static attitudeSample_t attHistory[ATT_HISTORY_SIZE];
static uint8_t attHistoryHead; // newest sample
static uint8_t attHistoryCount;

// Private functions
static float wrap180(float angle);
static void attitudeHistoryAdd(const AttitudeStateData *attitude, portTickType now);
static void attitudeHistoryGet(portTickType time, attitudeSample_t *sample);
static void targetDirection(const TrackingDataData *track, const FollowMeSettingsData *settings, const attitudeSample_t *att, float *azimuth, float *elevation);
static void targetUpdate(float azimuth, float elevation, portTickType pictureTime, const FollowMeSettingsData *settings);
static float climbRateToVarioThrust(float climbRate, const AltitudeHoldSettingsData *altSettings);

/**
 * @brief Handler for the FollowMe flight mode
 * @input: TrackingData, FollowMeSettings, AttitudeState, PositionState, ManualControlCommand
 * @output: StabilizationDesired, FollowMeStatus
 */
void followMeHandler(bool newinit)
{
    static bool inited = false;

    if (!inited) {
        inited = true;
        StabilizationDesiredInitialize();
        AttitudeStateInitialize();
        PositionStateInitialize();
        AltitudeHoldSettingsInitialize();
        TrackingDataInitialize();
        FollowMeSettingsInitialize();
        FollowMeStatusInitialize();
    }

    FollowMeSettingsData settings;
    FollowMeSettingsGet(&settings);
    TrackingDataData track;
    TrackingDataGet(&track);
    AttitudeStateData attitude;
    AttitudeStateGet(&attitude);
    float down;
    PositionStateDownGet(&down);

    portTickType now = xTaskGetTickCount();

    if (newinit) {
        memset(&fm, 0, sizeof(fm));
        fm.entryDown     = down;
        fm.lastRxFrames  = track.RxFrames; // do not use a frame received before entering the mode
        fm.lastFrameTime = now;
        fm.trackedTime   = now;
        fm.lastRunTime   = now;
        attHistoryCount  = 0;
    }

    attitudeHistoryAdd(&attitude, now);

    // process a new frame
    if (track.RxFrames != fm.lastRxFrames) {
        fm.lastRxFrames  = track.RxFrames;
        fm.lastFrameTime = now;

        if ((track.Valid == TRACKINGDATA_VALID_TRUE) && (track.Confidence >= settings.MinConfidence)) {
            // the picture is older than the frame. Without compensating that, turning towards the
            // object looks like a movement of the object, which overshoots and oscillates
            uint32_t age = (track.Age > 0) ? track.Age : settings.CameraDelay;
            portTickType pictureTime = now - age / portTICK_RATE_MS;

            attitudeSample_t att;
            attitudeHistoryGet(pictureTime, &att);

            float azimuth, elevation;
            targetDirection(&track, &settings, &att, &azimuth, &elevation);

            // start over after a gap or when the tracker switched to another object
            if (((now - fm.trackedTime) * portTICK_RATE_MS) > settings.TrackTimeout || track.TrackId != fm.trackId) {
                fm.targetValid = false;
            }
            targetUpdate(azimuth, elevation, pictureTime, &settings);
            fm.trackId     = track.TrackId;
            fm.trackedTime = now;
        }
    }

    // a frame that is too old does not count, also when the link died
    bool fresh = ((now - fm.lastFrameTime) * portTICK_RATE_MS) <= settings.TrackTimeout;
    // single frames without the object do not interrupt the movement
    bool tracking = fm.targetValid && ((now - fm.trackedTime) * portTICK_RATE_MS) <= settings.TrackTimeout;

    if (!tracking) {
        fm.targetValid = false;
    }

    FollowMeStatusData status;
    float yawRate   = 0.0f;
    float climbRate = 0.0f;
    float pitchTarget = 0.0f; // level, unless pitching to the object
    float pitchTargetRate = 0.0f;
    float altitude  = fm.entryDown - down; // relative to the altitude when entering the mode, positive up

    status.YawError = 0.0f;
    status.ElevationError = 0.0f;

    if (tracking) {
        status.State = FOLLOWMESTATUS_STATE_TRACKING;

        // where the object is now
        float predict   = fminf((float)((now - fm.targetTime) * portTICK_RATE_MS) * 1e-3f, PREDICT_MAX);
        float azimuth   = fm.azimuth + fm.azimuthRate * predict;
        // relative to the elevation of the camera axis when level, so 0 is the image center
        float elevation = fm.elevation + fm.elevationRate * predict - settings.CameraTilt;

        float yawError  = wrap180(azimuth - attitude.Yaw);
        yawRate = boundf(settings.YawPID.Kp * yawError + settings.YawPID.Kd * fm.azimuthRate, -settings.MaxYawRate, settings.MaxYawRate);

        float elevationError;
        if (settings.ElevationControl == FOLLOWMESETTINGS_ELEVATIONCONTROL_PITCH) {
            // this is the pitch that puts the object in the image center. It does not change while
            // the airframe is turning towards the object
            pitchTarget     = elevation;
            pitchTargetRate = fm.elevationRate;
            elevationError  = elevation - attitude.Pitch;
        } else {
            // positive when the object is above the image center of the level vehicle. Climbing changes
            // the elevation, so the delay of the filter would be inside the loop and make it oscillate
            elevationError = fm.elevationMeasured - settings.CameraTilt;
            // PD: the elevation changes while climbing, the D part slows down before the object is reached
            float error = elevationError + settings.ElevationTd * fm.elevationRate;
            if (fabsf(error) > settings.ElevationDeadband) {
                error    -= copysignf(settings.ElevationDeadband, error);
                climbRate = boundf(settings.ElevationKp * error, -settings.MaxClimbRate, settings.MaxClimbRate);
            }

            // stay within the altitude window around the entry altitude
            if ((climbRate > 0.0f && altitude >= settings.AltitudeWindow.Climb) ||
                (climbRate < 0.0f && altitude <= -settings.AltitudeWindow.Descent)) {
                climbRate = 0.0f;
            }
        }

        status.YawError = yawError;
        status.ElevationError = elevationError;
    } else {
        status.State = (fresh) ? FOLLOWMESTATUS_STATE_LOST : FOLLOWMESTATUS_STATE_NODATA;

        // level, hold heading and altitude, after LostTimeout optionally descend until landed
        uint32_t lostTime = (now - fm.trackedTime) * portTICK_RATE_MS;
        if (settings.LostAction == FOLLOWMESETTINGS_LOSTACTION_DESCEND && lostTime > settings.LostTimeout) {
            climbRate   = -fabsf(settings.LostDescentRate);
        } else if (settings.ElevationControl == FOLLOWMESETTINGS_ELEVATIONCONTROL_PITCH &&
                   lostTime <= (uint32_t)settings.TrackTimeout + settings.PitchHoldTime) {
            // stay tilted for a while, the object is most likely still there. Otherwise every short loss
            // swings the vehicle to level and back. Never descend like this
            pitchTarget = fm.pitchCmd;
        }
    }

    // move the pitch setpoint smoothly, it returns to level when the object stays lost
    float dT = fminf((float)((now - fm.lastRunTime) * portTICK_RATE_MS) * 1e-3f, PITCH_DT_MAX);
    fm.lastRunTime = now;
    pitchTarget    = boundf(pitchTarget, -settings.MaxPitch, settings.MaxPitch);
    // PD: the D part moves the setpoint along with a moving object instead of behind it
    float pitchRate = boundf(settings.PitchKp * (pitchTarget - fm.pitchCmd) + settings.PitchKd * pitchTargetRate, -settings.MaxPitchRate, settings.MaxPitchRate);
    fm.pitchCmdRate += (pitchRate - fm.pitchCmdRate) * dT / (PITCH_RATE_TAU + dT);
    fm.pitchCmd     += dT * fm.pitchCmdRate;
    if (fabsf(fm.pitchCmd) > settings.MaxPitch) {
        fm.pitchCmd     = boundf(fm.pitchCmd, -settings.MaxPitch, settings.MaxPitch);
        fm.pitchCmdRate = 0.0f;
    }

    StabilizationDesiredData stabilization;
    StabilizationDesiredGet(&stabilization);

    stabilization.Roll   = 0.0f;
    stabilization.Pitch  = fm.pitchCmd;
    stabilization.Yaw    = yawRate;
    stabilization.StabilizationMode.Roll  = STABILIZATIONDESIRED_STABILIZATIONMODE_ATTITUDE;
    stabilization.StabilizationMode.Pitch = STABILIZATIONDESIRED_STABILIZATIONMODE_ATTITUDE;
    stabilization.StabilizationMode.Yaw   = STABILIZATIONDESIRED_STABILIZATIONMODE_RATE;

    if (settings.ElevationControl == FOLLOWMESETTINGS_ELEVATIONCONTROL_PITCH &&
        settings.ThrustSource == FOLLOWMESETTINGS_THRUSTSOURCE_STICK) {
        // the pilot sets the thrust, so there is no descent after losing the object either
        float thrust;
        ManualControlCommandThrustGet(&thrust);
        climbRate = 0.0f;
        stabilization.Thrust = thrust;
        stabilization.StabilizationMode.Thrust = STABILIZATIONDESIRED_STABILIZATIONMODE_MANUAL;
    } else {
        AltitudeHoldSettingsData altSettings;
        AltitudeHoldSettingsGet(&altSettings);
        stabilization.Thrust = climbRateToVarioThrust(climbRate, &altSettings);
        stabilization.StabilizationMode.Thrust = STABILIZATIONDESIRED_STABILIZATIONMODE_ALTITUDEVARIO;
    }
    StabilizationDesiredSet(&stabilization);

    status.YawRateCmd     = yawRate;
    status.ClimbRateCmd   = climbRate;
    status.AltitudeOffset = altitude;
    FollowMeStatusSet(&status);
}

/**
 * Remember the attitude for attitudeHistoryGet()
 */
static void attitudeHistoryAdd(const AttitudeStateData *attitude, portTickType now)
{
    if (attHistoryCount > 0) {
        if ((now - attHistory[attHistoryHead].time) * portTICK_RATE_MS < ATT_HISTORY_MS) {
            return;
        }
        attHistoryHead = (attHistoryHead + 1) % ATT_HISTORY_SIZE;
    }
    if (attHistoryCount < ATT_HISTORY_SIZE) {
        attHistoryCount++;
    }
    attHistory[attHistoryHead].time  = now;
    attHistory[attHistoryHead].roll  = attitude->Roll;
    attHistory[attHistoryHead].pitch = attitude->Pitch;
    attHistory[attHistoryHead].yaw   = attitude->Yaw;
}

/**
 * Get the attitude at the given time, interpolated between the samples. Returns
 * the oldest or newest sample when the time is not covered by the history.
 */
static void attitudeHistoryGet(portTickType time, attitudeSample_t *sample)
{
    uint8_t index = attHistoryHead;

    *sample = attHistory[index];
    for (uint8_t i = 1; i < attHistoryCount && (int32_t)(sample->time - time) > 0; i++) {
        index = (index + ATT_HISTORY_SIZE - 1) % ATT_HISTORY_SIZE;
        const attitudeSample_t *older = &attHistory[index];

        if ((int32_t)(older->time - time) > 0) {
            *sample = *older;
            continue;
        }

        float k = (float)(time - older->time) / (float)(sample->time - older->time);
        sample->roll  = older->roll + k * wrap180(sample->roll - older->roll);
        sample->pitch = older->pitch + k * (sample->pitch - older->pitch);
        sample->yaw   = older->yaw + k * wrap180(sample->yaw - older->yaw);
        sample->time  = time;
    }
}

/**
 * Direction to the object relative to the horizontal plane. The image plane is
 * tilted by the mounting angle of the camera and by the attitude of the vehicle,
 * so turn the line of sight through the pixel by both. Otherwise the horizontal
 * and the vertical angle mix, most of all near the edges of the picture.
 */
static void targetDirection(const TrackingDataData *track, const FollowMeSettingsData *settings, const attitudeSample_t *att, float *azimuth, float *elevation)
{
    // line of sight in the camera frame: 1 forward, right, down
    const float right = boundf(track->X, -1.0f, 1.0f) * tanf(DEG2RAD(settings->CameraFOV.Horizontal * 0.5f));
    const float down  = boundf(track->Y, -1.0f, 1.0f) * tanf(DEG2RAD(settings->CameraFOV.Vertical * 0.5f));

    // body frame
    const float sinTilt  = sinf(DEG2RAD(settings->CameraTilt));
    const float cosTilt  = cosf(DEG2RAD(settings->CameraTilt));
    const float bodyForward = cosTilt + sinTilt * down;
    const float bodyDown    = cosTilt * down - sinTilt;

    // level frame with the heading of the vehicle
    const float sinRoll  = sinf(DEG2RAD(att->roll));
    const float cosRoll  = cosf(DEG2RAD(att->roll));
    const float sinPitch = sinf(DEG2RAD(att->pitch));
    const float cosPitch = cosf(DEG2RAD(att->pitch));

    const float y = cosRoll * right - sinRoll * bodyDown;
    const float z = sinRoll * right + cosRoll * bodyDown;
    const float levelForward = cosPitch * bodyForward + sinPitch * z;
    const float levelDown    = cosPitch * z - sinPitch * bodyForward;

    *azimuth   = att->yaw + RAD2DEG(atan2f(y, levelForward));
    *elevation = RAD2DEG(atan2f(-levelDown, sqrtf(levelForward * levelForward + y * y)));
}

/**
 * Critically damped filter for the direction and the movement of the object
 * (alpha-beta filter with both poles at exp(-dt / FilterTime)).
 */
static void targetUpdate(float azimuth, float elevation, portTickType pictureTime, const FollowMeSettingsData *settings)
{
    float dt = fmaxf((float)(int32_t)(pictureTime - fm.targetTime) * (float)portTICK_RATE_MS * 1e-3f, FRAME_DT_MIN);
    float azimuthError   = wrap180(azimuth - (fm.azimuth + fm.azimuthRate * dt));
    float elevationError = elevation - (fm.elevation + fm.elevationRate * dt);

    fm.targetTime = pictureTime;
    fm.elevationMeasured = elevation;

    if (!fm.targetValid || settings->FilterTime <= 0.0f || fabsf(azimuthError) > TARGET_JUMP || fabsf(elevationError) > TARGET_JUMP) {
        fm.targetValid   = true;
        fm.azimuth       = wrap180(azimuth);
        fm.elevation     = elevation;
        fm.azimuthRate   = 0.0f;
        fm.elevationRate = 0.0f;
        return;
    }

    const float pole  = expf(-dt / settings->FilterTime);
    const float alpha = 1.0f - pole * pole;
    const float beta  = (1.0f - pole) * (1.0f - pole);

    fm.azimuth       = wrap180(fm.azimuth + fm.azimuthRate * dt + alpha * azimuthError);
    fm.elevation    += fm.elevationRate * dt + alpha * elevationError;
    fm.azimuthRate   = boundf(fm.azimuthRate + beta * azimuthError / dt, -settings->MaxYawRate, settings->MaxYawRate);
    fm.elevationRate = boundf(fm.elevationRate + beta * elevationError / dt, -settings->MaxYawRate, settings->MaxYawRate);
}

static float wrap180(float angle)
{
    while (angle > 180.0f) {
        angle -= 360.0f;
    }
    while (angle < -180.0f) {
        angle += 360.0f;
    }
    return angle;
}

/**
 * Invert the ALTITUDEVARIO stick curve of stabilizationAltitudeHold():
 * rate = (k * x^3 + (255 - k) * x) / 255 * ThrustRate, k = ThrustExp, x = 0..1
 * @param climbRate desired climb rate, m/s, positive up
 * @return thrust input for StabilizationDesired in ALTITUDEVARIO mode
 */
static float climbRateToVarioThrust(float climbRate, const AltitudeHoldSettingsData *altSettings)
{
    if (fabsf(climbRate) < VARIO_MIN_RATE || altSettings->ThrustRate <= 0.0f) {
        return VARIO_NEUTRAL;
    }

    const float k    = (float)altSettings->ThrustExp;
    const float rate = fabsf(climbRate) / altSettings->ThrustRate;
    float x = 1.0f;

    if (rate < 1.0f) {
        // the curve is monotonic, bisect
        float lo = 0.0f;
        float hi = 1.0f;
        for (int i = 0; i < VARIO_ITERATIONS; i++) {
            x = 0.5f * (lo + hi);
            if ((k * x * x * x + (255.0f - k) * x) / 255.0f < rate) {
                lo = x;
            } else {
                hi = x;
            }
        }
        x = hi;
    }

    float thrust = (climbRate > 0.0f) ?
                   VARIO_NEUTRAL + VARIO_DEADBAND + VARIO_SPAN * x :
                   VARIO_NEUTRAL - VARIO_DEADBAND - VARIO_SPAN * x;

    return boundf(thrust, VARIO_MIN_THRUST, 1.0f);
}

#endif /* ifndef PIOS_EXCLUDE_ADVANCED_FEATURES */

/**
 * @}
 * @}
 */
