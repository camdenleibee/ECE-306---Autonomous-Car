# Project 7: calibrated difference PD and fixed route

## What changed

Normal following has ONE controller: PD using both calibrated detector readings.
The edge-sensor selector, white-sensor guard, bounce-follow selector, reversal
votes, and all lap/turn/center duration teaching have been removed.
SW2 still performs ambient/white/black calibration. SW1 starts or stops a run.

Hardware pin mappings, Timer B3 PWM, the fixed DAC startup ramp, ADC acquisition,
switch debounce, motor polarity interlocks, and command watchdog are unchanged.
The DAC settings in macros.h remain 1850/1855; no automatic turn-voltage changes
were introduced. Alignment PWM is reduced from 35000 to 30000. Verify it turns
without stalling; a numeric floor does not guarantee safe motor operation.

## Route

1. Calibrate with SW2: ambient with emitter off, then both sensors on white,
   then both on black with the emitter on.
2. SW1 enables the emitter and waits at least 1 second and for DAC_ready.
3. Drive forward until either normalized detector reaches 500. Continue forward
   for P7_APPROACH_ADVANCE_MS (120 ms), then stop for 4 seconds. This short fixed
   overrun moves the wheel pivot closer to tape reached first by the front sensors.
   The timer starts ONCE at first contact; later sensor changes do not extend it.
4. Rotate in P7_TRAVEL_CLOCKWISE direction at P7_ALIGN_DUTY (30000).
   At least one sensor must see white (<=450), indicating departure from the
   original contact. Then stop immediately when BOTH sensors reach 800.
5. Stay stopped for 500 ms. If BOTH readings remain >=800 for 120 ms of
   fresh observations, start PD. Otherwise make an 80 ms alignment pivot:
   stronger right signal -> pivot right, stronger left -> pivot left.
   When both signals are weak, retain the previous search direction.
   Stop early if both reach 800, then settle and recheck again. Reversals
   always pass through the stopped pause. No forward nudge was added.
   A missed initial 5000 ms sweep also enters these fine adjustments rather
   than immediately failing. One 12000 ms deadline covers initial rotation,
   all adjustment pulses, stopped waits, and confirmation. Only an exhausted
   overall search, ADC failure, or motor fault stops the attempt with an error.
6. Follow using PD for P7_LAP_TIME_MS * P7_LAP_COUNT (21500 * 2 = 43000 ms).
7. Stop 500 ms, pivot inward for 400 ms, stop 500 ms, drive forward 2000 ms,
   then stop and turn the emitter off.

Alignment confirms sensor placement, NOT an exact tangent heading. Both sensors
can read black while the chassis is at different angles. This must be tested
physically. The timed laps, final angle, and distance to center are estimates.
The final pivot uses the configured travel direction, not reversal counts:
clockwise travel -> clockwise inward pivot; counterclockwise -> counterclockwise.

## Following calculation

Each sensor is independently normalized:
normalized = (raw - white) * 1000 / (black - white), clamped to 0..1000.

At each nominal 10 ms control opportunity, a fresh pair is required. Readings
are smoothed halfway toward the new values (FILTER_DIVISOR=2).

error = filtered_right - filtered_left - P7_DIFFERENCE_TARGET
P = P7_KP * error
D = P7_KD * (error - previous_error) * P7_CONTROL_MS / elapsed_since_last_PD
correction = (P + D) / P7_GAIN_DIVISOR

Errors within +/-25 become zero. The first sample and first post-recovery
sample suppress D. Wide signed intermediate arithmetic avoids 16-bit products.
Correction is clamped to +/-30000 and changes at most 10000 per update.
Positive correction reduces RIGHT forward duty, steering right.
Negative correction reduces LEFT forward duty, steering left.
Final PD wheel commands are clamped to 15000..48000. Neither normal PD command
reverses a wheel. The DAC stays at its fixed operating setting.

P7_DIFFERENCE_TARGET starts at zero (equal normalized signals). If a desired
position has a repeatable nonzero normalized right-left difference, enter that
difference here. Do not use raw ADC differences as normalized offsets.

Both detectors fully saturated at 1000 provide zero difference and no local
position information. Calibrate using representative black placement and fixed
sensor height. Your reported right=3013 and left=2866 exceed earlier black
measurements: inspect normalized values to identify clipping. This controller
cannot infer an unseen offset when both readings remain identical.

## Emergency line-loss recovery

This is a fallback, not bounce following. If BOTH normalized readings fall
below 450, motor drive is removed immediately. Search direction is remembered
from the last nontrivial difference while BOTH sensors still had readings >=450.
If there was no usable direction, configured travel direction is the fallback.
This is a heuristic: two sensors cannot always determine which side a lost line
occupies.

Wait stopped at least 100 ms before pivoting at duty 25000 (unchanged by the stronger-PD update). Pivot only in the
remembered direction until BOTH sensors reach 650. Stop, wait another 100 ms,
and recheck BOTH before resuming PD with fresh filter/derivative history.
If they drift off during settling, continue the same bounded search.
The entire search, including waits, has ONE 3000 ms deadline. Failure stops
with ERR LINE. A reverse wheel is still used during emergency search, initial
alignment, and the final pivot; normal PD following is forward-only.
No automatic alternating left/right bounce controller remains.

ADC/control freshness checks and the independent motor command lease remain.
A stale sensor stream, stalled foreground, or motor fault stops the route.
Never disable these checks to hide an alignment or tracking problem.

## LCD and debugging

The last two LCD rows remain RAW LFT/RGT ADC readings, not normalized values.
CHECK LINE means stopped alignment confirmation. ADJUSTING means an 80 ms
fine-alignment pulse. RECOVER L/R means the emergency line-loss search is active,
not normal PD. ERR ALIGN means the overall alignment deadline was exhausted.
Steering_Error() returns the latest deadbanded error; Steering_Correction()
returns the limited correction. filtered_left/right can be watched in CCS.
LCD updates are slower than steering and do not determine the control rate.

## Initial tuning

- First test with wheels raised: confirm left/right motor naming and SW1 stop.
- Use charged batteries, then perform the same calibration for every run.
- Keep DAC, motor baselines, sensor height, timing, and limits fixed.
- Current trial settings are KP=100 and KD=10. These gains are not physically verified.
  Set KD=0 to tune P alone, then add D in small steps if it weaves.
- Verify positive error actually steers back toward the desired position.
  Wrong steering sign must be corrected before increasing gains.
- Increase KP modestly if it drifts slowly despite correct steering direction;
  decrease it if it oscillates strongly. Frequent emergency searches are NOT
  successful PD tracking.
- Adjust DIFFERENCE_TARGET only from normalized readings at a desired position.
- ALIGN_BLACK_LEVEL=800 is the near-black requirement. Increase it to demand
  closer-to-black readings; decrease cautiously if real geometry cannot reach it.
- ALIGN_DUTY=30000 controls the initial pivot AND fine-alignment pulses.
  ALIGN_ADJUST_MS=80 controls each fine correction's duration.
  RECOVERY_DUTY=25000 controls ONLY emergency line-loss search.
  Reducing either duty reduces commanded drive, not a guaranteed measured speed.
  If a motor stalls, stop immediately and raise the duty slightly. Do not leave
  stalled motors powered. The recovery compile-time floor of 20000 is only a
  numeric guard, not a validated safe operating threshold.
  EXIT_DUTY and EXIT_TURN_MS control the final pivot.
- LAP_TIME_MS, LAP_COUNT, EXIT_TURN_MS, and CENTER_DRIVE_MS are fixed settings.
  Zero is rejected; it no longer enables teaching.
- Keep the 10 ms control clock unchanged while tuning. Changing it requires
  matching timer counts and reconsidering filtering, motor lease, and gains.

Rebuild and flash from CCS after editing. Compilation and software simulations
do not establish physical heading, reliable motor voltage, or tuned gains.

## Function/variable walkthrough

### Route (movement.c)

Movement_Init -> Calibration_Start: motors off, capture ambient/white/black with SW2.
Movement_Process consumes button requests. SW1 during an active route stops first;
SW2 has no duration-learning meaning and is ignored by the active route.
Begin_Run enables IR and initializes the total-run clock.
Set_State changes a route state and restarts its elapsed-time reference.
Finish_Run removes drive, disables IR, latches any error, and freezes the clock.
Read_Fresh_Detectors accepts only a new pair publication and normalizes both values.
Wait_Process requires the start delay plus DAC_ready before requesting forward.
Approach_Process starts a fixed overrun when either normalized signal reaches the
contact threshold. Approach_Advance_Process keeps the existing forward command for
120 ms, then stops and enters the unchanged pre-alignment pause.
Spin_Along_Circle starts the configured initial pivot after the contact pause.
Align_Process first requires departure from initial contact, then stops on both
near-black. Its continuous-sweep timeout now hands over to fine adjustment.
Confirm_Alignment waits stopped, checks both signals, and either starts PD after
stable confirmation or requests a short direction-selected correction.
Alignment_Adjust_Process bounds that pulse and stops early on both-near-black.
Follow_Process services steering or ends following on the fixed timed deadline.
Spin_Inward/Exit_Turn_Process perform the configured timed inward pivot.
Center_Process ends the final forward command. Display getters do not move motors.

state_started measures just one state's wait; alignment_started measures the ENTIRE
alignment attempt across many state transitions. black_started measures only the
current passing stopped confirmation interval. follow_started excludes approach and
alignment, but following's fixed deadline includes emergency recovery time.
left_initial_contact means the car has LEFT the original contact. It is NOT a flag
about the left detector. alignment_direction remembers a signed fine-adjustment side.

### Steering (steering.c)

Steering_Reset seeds current filter values and suppresses the first D calculation.
Steering_Process checks service timing, pair freshness, line-loss status, and filters.
Follow_PD forms the calibrated difference error, applies deadband, and combines P/D.
Apply_Correction clamps magnitude, slew-limits changes, and slows one forward wheel.
Limit_Duty bounds final PD duties before unsigned conversion.
Begin_Recovery stops immediately after both signals drop below the loss threshold.
Recover_Line runs STOP -> TURN -> SETTLE -> normal PD, within ONE shared deadline.
Steering_Error/Steering_Correction expose the last deadbanded error and limited output.
Steering_Recovery_Direction is for emergency-search status, not ordinary PD turns.

filtered_left/right are smoothed normalized signals. previous_error is D history;
previous_control is output slew-limit history. last_pd measures actual PD spacing.
last_control measures foreground service, last_adc measures fresh pair observation,
and last_sequence is a publication VERSION, not a timer. last_line_direction retains
a likely search side while both sensors still have useful signal; it is a heuristic.

### Sensors, motor commands, and display

Sensors_Read protects a consistent snapshot against ADC ISR updates.
Normalize/Sensors_Normalize independently map each detector's white/black endpoints.
Calibration_Process advances prompts and nonblocking averaged captures; raw ambient
values validate emitter response but are not subtracted from normalized readings.

Motor_Forward -> Command_Motors writes only the selected forward PWM channels after
disabling opposite direction channels. Directions_Conflict prevents unsafe polarity
changes. Stop_Outputs forces outputs low as well as zeroing compare registers.
Motor_Keepalive renews the active command lease; Motor_Timer_Tick stops drive if
foreground service ceases. Motor_Stop is usable from foreground or ISR.
These interlocks were commented, not changed by the alignment update.

Motion_Display formats status/time/raw sensors. Display_Process performs slow LCD
transfers in foreground. Its refresh rate does not set PD's update interval.

## Troubleshooting: what to inspect before changing settings

| Symptom | Inspect first | Adjustment |
| --- | --- | --- |
| Nothing moves | Calibration READY, DAC_ready, battery, motor fault | Fix the cause; do not weaken interlocks |
| Pivot starts too far behind tape | APPROACH_ADVANCE_MS | Increase the 120 ms overrun in 20-40 ms steps; decrease if it overshoots |
| Initial turn stops off tape | ADJUSTING / stopped raw and normalized values | Fine corrections now retry automatically |
| Each fine adjustment overshoots | ALIGN_ADJUST_MS and ALIGN_DUTY | Reduce pulse duration first, then duty cautiously |
| Fine adjustment moves away | Physical wheel labels and sensor direction | Verify sign/geometry before raising gains |
| Initial spin lasts too long | ALIGN_TIMEOUT_MS | Shorten continuous sweep; total deadline still applies |
| Keeps making adjustments | Both normalized signals and clipping | Check calibration/geometry; avoid endlessly extending timeout |
| Emergency swing too fast | RECOVERY_DUTY | Lower in small steps only if motors still rotate reliably |
| Emergency search fails | Remembered direction and actual sensor geometry | Inspect why the line was lost; increasing timeout alone may not help |
| PD correction weak | Error and limited correction | Increase KP modestly unless already output-limited |
| Rapid weaving | KP, KD, filter noise | Tune P first with KD=0, then add D gradually |
| Both normalized values always 1000 | Black calibration and sensor placement | Controller cannot see position changes on a saturated plateau |
| Leaves circle too early/late | LAP_TIME_MS and LAP_COUNT | Adjust fixed duration; time is not measured distance |
| Final pivot angle wrong | EXIT_TURN_MS, EXIT_DUTY, battery | Adjust duration experimentally |
| Center travel wrong distance | CENTER_DRIVE_MS | Adjust forward duration, not lap time |

Statement and variable comments are inline beside the code they describe.
Only whole-function explanations are above functions. Structural braces/includes
are not padded with redundant comments. Comments do not add control behavior.

## Front-sensor approach overrun

APPROACH -> first black -> APPROACH_ADVANCE (120 ms forward) ->
INTERCEPT_WAIT (4000 ms stopped) -> existing ALIGN / stopped fine corrections.

Only the entry placement changed in this revision. PD gains, calibrated difference
logic, circle bias (none added), and emergency-search behavior are unchanged.
The 120 ms setting is a starting test, not a measured distance. The 3-inch wheel
spacing and 36-inch circle diameter do not tell us the sensor-to-axle distance or
actual forward speed, so tune by watching where the wheel pivot stops relative
to the tape. Start with short adjustments and clear space around the vehicle.
An overly long advance can carry the sensors past tape and make alignment worse.
Setting the advance to 0 disables the intentional timed overrun.
This entry change alone does not fix a recovery maneuver that turns too far.

## Stronger PD authority after the measured PWM test

The motor test needed left=15000 and right=45000 to create a tight curve. The old
controller could request only a 12000 reduction (45000 -> 33000). This revision
permits a full 30000 reduction (45000 -> 15000), symmetrically on either wheel.
No fixed circle bias, forced minimum correction, software on/off governor, or
new bounce-follow mode was added.

Current trial settings:
- KP=100, KD=10, gain divisor=1.
- MAX_CORRECTION=30000.
- CORRECTION_STEP=10000 per update (10 ms nominal).
- PWM_MIN=15000; PWM_MAX=48000; forward baselines remain 45000 each.

For steady filtered error with D=0, after the slew limit settles:
error +250 -> right 20000, left 45000 (25000 difference, steer right).
error +300 -> right 15000, left 45000 (30000 difference, steer right).
error -250 -> right 45000, left 20000 (25000 difference, steer left).
error -300 -> right 45000, left 15000 (30000 difference, steer left).
error 0 -> both at their unchanged forward baselines.

The first update cannot jump from zero correction straight to 30000; it can change
by 10000. Sensor filtering and the actual fresh-pair rate add response delay.
At constant error, D tends to zero. Nonzero D can temporarily strengthen or oppose P.
These are commanded PWM counts, not measured wheel speed ratios.

main now calls Movement_Process(start, action) again, not PWM_Test_Process.
The user's temporary test function, 15000/45000 values, and 2000 ms duration remain
saved but unused. Perform SW2 calibration, then SW1 starts the automatic route.
DAC settings and every initial alignment/emergency recovery setting are unchanged.

PWM already switches power on/off in hardware. Additional slow stop/start pulses
would create a different discontinuous steering method, not fix PD's insufficient
output range. PD now varies the command continuously from zero to full correction;
forcing 25000 for every nonzero error would instead behave like threshold steering.

A 15000 command may stall a motor under some loads. The PWM experiment shows turning
response, not continuous thermal safety. Stop immediately if a wheel stalls.
No current, temperature, or encoder feedback detects motor stall in this firmware.
Keep the DAC as the overall speed-control mechanism. If both normalized readings
remain clipped at 1000, their difference remains zero; stronger gains cannot fix
that missing position information. This revision does not claim to solve alignment.
