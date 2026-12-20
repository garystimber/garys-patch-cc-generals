# Workshop helpers: talk to the QA Test API (NDJSON over 127.0.0.1) of a workshop server/client started by
# scripts/workshop.ps1. QA builds only (win32-netcode-qa). Example:
#   Import-Module .\scripts\lib\Workshop.psm1
#   $ids = Send-Ws spawn @{ template='AmericaTankCrusader'; owner=0; x=1000; y=1000; count=3 }
#   Send-Ws order @{ ids=$ids; action='attack'; target=$enemy[0] }
#   Send-WsClient camera.lookAt @{ x=1000; y=1000 }; Send-WsClient capture.png @{ path='C:\tmp\shot.png' }

$script:ServerPort = 19110
$script:ClientPort = 19111
$script:NextId = 1

function Set-WsPorts([int]$Server = 19110, [int]$Client = 19111) { $script:ServerPort = $Server; $script:ClientPort = $Client }

function Invoke-WsRaw([int]$Port, [string]$Cmd, [hashtable]$WsArgs = @{}, [int]$TimeoutMs = 15000)
{
    $req = @{ id = $script:NextId; cmd = $Cmd; args = $WsArgs } | ConvertTo-Json -Compress -Depth 6
    $script:NextId++
    $c = New-Object System.Net.Sockets.TcpClient
    try {
        $c.Connect('127.0.0.1', $Port)
        $c.ReceiveTimeout = $TimeoutMs
        $s = $c.GetStream()
        $b = [Text.Encoding]::UTF8.GetBytes($req + "`n")
        $s.Write($b, 0, $b.Length)
        $r = New-Object IO.StreamReader($s, [Text.Encoding]::UTF8)
        $line = $r.ReadLine()
        $o = $line | ConvertFrom-Json
        if (-not $o.ok) { throw "[$Cmd] $($o.error)" }
        return $o.result
    } finally { $c.Close() }
}

# Server workshop commands: templates, players, spawn, order, power, owner, damage, kill, money, rank, science,
# upgrade, clear (the "ws." prefix is added). Any other server.* test API command works with the full name.
function Send-Ws([string]$Cmd, [hashtable]$WsArgs = @{})
{
    if ($Cmd -notmatch '\.') { $Cmd = "ws.$Cmd" }
    Invoke-WsRaw $script:ServerPort $Cmd $WsArgs
}

# Client commands: camera.lookAt, capture.png, state.summary, objects.list, selection.get, key.press, ...
function Send-WsClient([string]$Cmd, [hashtable]$WsArgs = @{}) { Invoke-WsRaw $script:ClientPort $Cmd $WsArgs }

# Look at a spot and save a screenshot from the client.
function Save-WsShot([double]$X, [double]$Y, [string]$Path, [int]$WaitFrames = 20)
{
    Send-WsClient camera.lookAt @{ x = $X; y = $Y } | Out-Null
    Send-WsClient wait.frames @{ n = $WaitFrames } | Out-Null
    Send-WsClient capture.png @{ path = $Path } | Out-Null
    $Path
}

# Spawn every buildable unit of a side in a grid (one of each) for owner 0 and return @{name=id}.
# Owner is a player index: 0 = neutral, 1 = civilian, 2 = first human, 3+ = next slots (see Send-Ws players).
function Show-WsSide([string]$Side, [double]$X, [double]$Y, [int]$Owner = 2, [string]$Category = '', [double]$Spacing = 70)
{
    $list = Send-Ws templates @{ side = $Side; category = $Category }
    $list = @($list | Where-Object { $_.category -ne 'structure' -or $Category -eq 'structure' })
    $per = [Math]::Max(1, [Math]::Ceiling([Math]::Sqrt($list.Count)))
    $out = [ordered]@{}
    for ($i = 0; $i -lt $list.Count; $i++) {
        $ids = Send-Ws spawn @{ template = $list[$i].name; owner = $Owner; x = $X + ($i % $per) * $Spacing; y = $Y + [Math]::Floor($i / $per) * $Spacing }
        $out[$list[$i].name] = @($ids)[0]
    }
    $out
}

Export-ModuleMember -Function Set-WsPorts, Invoke-WsRaw, Send-Ws, Send-WsClient, Save-WsShot, Show-WsSide
