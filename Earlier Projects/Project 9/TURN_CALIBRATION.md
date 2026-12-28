# Measured turn commands

User measured these turn durations on November 18, 2026.
The commands use PIN 1019 and durations in milliseconds.

| Movement | Duration | Command |
| --- | --- | --- |
| Right 90 degrees | 640 ms | `^1019R0640` |
| Left 90 degrees | 600 ms | `^1019L0600` |
| Right 45 degrees | 330 ms | `^1019R0330` |
| Left 45 degrees | 301 ms | `^1019L0301` |

The project currently specifies pivot PWM 15000 out of a 50005-count period.
Keep the pivot PWM, motor supply setting, and test surface consistent when using
these measurements; battery condition and wheel slip can change the angles.
These are saved reference measurements, not automatic angle feedback.

## Send two movements on one line

Concatenate complete tokens with no spaces, quotes, or punctuation between them:

`^1019F2000^1019R0640`

Append CR-LF once at the end of the whole line. The car validates the entire line,
queues both movements, and executes forward for 2000 ms followed by a 640 ms
right spin, with a 110 ms settling interval before each movement.
An invalid token rejects the entire line. Send stop `^1019S0000` separately;
it cancels the active movement and clears pending movements.

Magic Smoke appends CR-LF automatically. Its command field should contain the
tokens only. PowerShell single quotes delimit a string and must not be copied
into the phone command field.
