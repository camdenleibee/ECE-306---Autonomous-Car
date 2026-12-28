# Send a small TCP test message to the ESP32; this does not expect an application reply.
param(
    [Parameter(Mandatory = $true)]
    [string]$Address,                         # Use the current station IP shown on the car's LCD.
    [int]$Port = 8080,                       # Match IOT_TCP_PORT_TEXT in iot.c.
    [string]$Message = 'Hello WiFi'           # Keep the initial ASCII test short enough for a 64-byte data chunk.
)

$ErrorActionPreference = 'Stop'              # Report connection or write failures instead of implying success.
$wifiClient = [System.Net.Sockets.TcpClient]::new() # Open a TCP client separate from the Termite USB connection.
try {
    $wifiConnect = $wifiClient.ConnectAsync($Address, $Port) # Begin connecting to the car's server.
    if (-not $wifiConnect.Wait(5000)) {      # Bound the host-side connection wait to five seconds.
        throw 'TCP connection timed out. Check the LCD IP and that both devices use the same network.'
    }
    $wifiStream = $wifiClient.GetStream()    # Obtain the established connection's byte stream.
    $wifiStream.WriteTimeout = 5000          # Bound the host-side write operation too.
    $wifiPayload = [System.Text.Encoding]::ASCII.GetBytes($Message + "`r`n") # Include line endings for later command assembly.
    if ($wifiPayload.Length -gt 64) {        # Match this reception milestone's bounded per-chunk storage.
        throw 'Use a test message of at most 62 ASCII characters, leaving two bytes for CR/LF.'
    }
    $wifiStream.Write($wifiPayload, 0, $wifiPayload.Length) # Send the message over Wi-Fi, not through Termite.
    Write-Output "Sent $($wifiPayload.Length) bytes to ${Address}:$Port. Check iot_last_message in CCS or +IPD output in Termite."
} finally {
    $wifiClient.Dispose()                   # Close the TCP connection even when the test encounters an error.
}
