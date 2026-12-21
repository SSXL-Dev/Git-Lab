# WolfCore Engine launcher for Windows (Windows PowerShell + WinForms, nothing to install).

# The same design and the same settings as the Android app and the Linux launcher, laid out wide:

# Games, Settings and Guide pages, one settings page per game, one card per game.

Add-Type -AssemblyName System.Windows.Forms

Add-Type -AssemblyName System.Drawing

[System.Windows.Forms.Application]::EnableVisualStyles()



$script:Here = $PSScriptRoot

$script:Root = if ($env:WOLFCORE_DIR) { $env:WOLFCORE_DIR } else { Split-Path -Parent $PSScriptRoot }

$script:ConfDir = Join-Path $env:APPDATA 'wolfcore'

$script:ConfFile = Join-Path $script:ConfDir 'launcher.json'

$script:Log = Join-Path $script:ConfDir 'engine.log'

$script:Repo = 'https://github.com/SSXL-Dev/WolfCore-Engine'

$script:Starter = Join-Path (Join-Path $script:Root 'bin') 'wolfcore.bat'

$script:Version = ''

if (Test-Path (Join-Path $script:Here 'VERSION')) { $script:Version = (Get-Content (Join-Path $script:Here 'VERSION') -Raw).Trim() }

$Dot = [string][char]0x00B7

$ArrowLeft = [string][char]0x2190

$PlayMark = [string][char]0x25B6

$MenuMark = [string][char]0x2630



$script:Notice = 'This version uses a newer protocol than rtcwcoop 1.0.2 and the other official releases, so it cannot play with them. To play together across Android, Linux and Windows, everyone needs WolfCore Engine.'

$script:Modes = @('AMOLED', 'Dark', 'Light', 'Auto')

$script:Themes = @{

  'AMOLED' = @{ bg = '#000000'; card = '#0D141B'; field = '#18212A'; line = '#2C3844'; text = '#F5F9FC'; sub = '#A3B1BF'; on = '#120B24' }

  'Dark'   = @{ bg = '#0E1419'; card = '#151C23'; field = '#1D2630'; line = '#2A3541'; text = '#E8EEF4'; sub = '#93A1AF'; on = '#1A1100' }

  'Light'  = @{ bg = '#F2F7FB'; card = '#FFFFFF'; field = '#E8F0F6'; line = '#D3E0EA'; text = '#0E1A24'; sub = '#5A6B7B'; on = '#FFFFFF' }

}

$script:Accents = @(

  @('Amber', '#F59E0B'), @('Sky Blue', '#38BDF8'), @('Lime Green', '#84CC16'),

  @('Violet', '#A78BFA'), @('Crimson', '#F43F5E'), @('Teal', '#14B8A6'))

$script:Backgrounds = @(

  @('None', ''), @('Accent', 'accent'), @('Night', '#3B5BDB'),

  @('Aurora', '#14B8A6'), @('Sunset', '#EC4899'), @('Ocean', '#0EA5E9'))

$script:Games = @(

  @{ key = 'sp';   name = 'Single Player'; title = 'RTCW Single Player'; sub = 'RTCW campaign';         need = 'pak0.pk3';    color = '#4ADE80'; art = 'game_icon_sp.png' },

  @{ key = 'mp';   name = 'Multiplayer';   title = 'RTCW Multiplayer';   sub = 'RTCW online';           need = 'mp_pak0.pk3'; color = '#F87171'; art = 'game_icon_mp.png' },

  @{ key = 'coop'; name = 'Co-op';         title = 'RTCW Coop';          sub = "RTCW Coop $Dot coopmain"; need = 'pak0.pk3';    color = '#60A5FA'; art = 'game_icon_coop.png' })

$script:MoveNames = @('Analog stick (appears where you click)', 'Analog stick (fixed place)', 'Square pad')

$script:LookNames = @('Drag anywhere', 'Square pad')

$script:DetailNames = @('High', 'Medium', 'Low', 'Lowest')



# ---------------------------------------------------------------- settings file (same keys as the Linux launcher)

function Load-Conf {

  $c = @{}

  if (Test-Path $script:ConfFile) {

    try { (Get-Content $script:ConfFile -Raw | ConvertFrom-Json).PSObject.Properties | ForEach-Object { $c[$_.Name] = $_.Value } } catch { }

  }

  return $c

}

function Save-Conf {

  try {

    New-Item -ItemType Directory -Force -Path $script:ConfDir | Out-Null

    ($script:Conf | ConvertTo-Json) | Set-Content -Path $script:ConfFile -Encoding UTF8

  } catch { }

}

function Get-Opt($name, $default) { if ($script:Conf.ContainsKey($name) -and $null -ne $script:Conf[$name]) { return $script:Conf[$name] } else { return $default } }

function Set-Opt($name, $value) { $script:Conf[$name] = $value; Save-Conf }

function GetG($key, $name, $default) { return Get-Opt ("{0}_{1}" -f $key, $name) $default }

function SetG($key, $name, $value) { Set-Opt ("{0}_{1}" -f $key, $name) $value }

$script:Conf = Load-Conf



function C($hex) { return [System.Drawing.ColorTranslator]::FromHtml($hex) }

# one look on every system: dark, with a violet accent
function Theme-Name { return 'AMOLED' }

function Pal($k) { return C ($script:Themes['AMOLED'][$k]) }

function Accent-Hex { return '#A78BFA' }

function Glow-Hex { return '#A78BFA' }

function Font($size, $bold = $false) {

  $style = if ($bold) { [System.Drawing.FontStyle]::Bold } else { [System.Drawing.FontStyle]::Regular }

  return New-Object System.Drawing.Font('Segoe UI', [single]$size, $style)

}

function Has-File($folder, $name) { return (Test-Path (Join-Path (Join-Path $script:Root $folder) $name)) }

function Any-Game-Files { return ((Has-File 'main' 'pak0.pk3') -or (Has-File 'main' 'mp_pak0.pk3')) }



# ---------------------------------------------------------------- small builders

function Round-Path($w, $h, $r) {
  $p = New-Object System.Drawing.Drawing2D.GraphicsPath
  $d = [Math]::Max(2, [Math]::Min($r * 2, [Math]::Min($w, $h)))
  $p.AddArc(0, 0, $d, $d, 180, 90); $p.AddArc($w - $d, 0, $d, $d, 270, 90)
  $p.AddArc($w - $d, $h - $d, $d, $d, 0, 90); $p.AddArc(0, $h - $d, $d, $d, 90, 90)
  $p.CloseFigure()
  return $p
}

function Set-Round($c, $r) {
  $apply = { param($s, $e) if ($s.Width -gt 4 -and $s.Height -gt 4) { $old = $s.Region; $s.Region = New-Object System.Drawing.Region((Round-Path $s.Width $s.Height $r)); if ($old) { $old.Dispose() } } }.GetNewClosure()
  $c.Add_Resize($apply)
  & $apply $c $null
}

function Tint($hex, $a) {
  $b = Pal 'card'; $c = C $hex
  return [System.Drawing.Color]::FromArgb([int]($b.R + ($c.R - $b.R) * $a), [int]($b.G + ($c.G - $b.G) * $a), [int]($b.B + ($c.B - $b.B) * $a))
}

function Icon-Image($name, $size) {
  $path = Join-Path (Join-Path $script:Here 'art') ($name + '.png')
  if (-not (Test-Path $path)) { return $null }
  $src = New-Object System.Drawing.Bitmap($path)
  $bmp = New-Object System.Drawing.Bitmap($size, $size)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.InterpolationMode = 'HighQualityBicubic'; $g.SmoothingMode = 'AntiAlias'
  $g.DrawImage($src, 0, 0, $size, $size)
  $g.Dispose(); $src.Dispose()
  return $bmp
}

function New-Label($text, $size, $bold, $colorKey, $x = 0, $y = 0) {

  $l = New-Object System.Windows.Forms.Label

  $l.Text = $text; $l.AutoSize = $true; $l.Font = Font $size $bold

  $l.ForeColor = if ($colorKey -eq 'accent') { C (Accent-Hex) } else { Pal $colorKey }

  $l.BackColor = [System.Drawing.Color]::Transparent

  $l.Location = New-Object System.Drawing.Point($x, $y)

  return $l

}

function New-Card($height) {
  $p = New-Object System.Windows.Forms.Panel
  $p.Height = $height; $p.Width = 600
  $p.BackColor = Pal 'card'
  $p.Margin = New-Object System.Windows.Forms.Padding(0, 0, 0, 12)
  $line = Pal 'line'
  $p.Add_Paint({ param($s, $e) $e.Graphics.SmoothingMode = 'AntiAlias'; $pen = New-Object System.Drawing.Pen($line); $pp = Round-Path ($s.Width - 1) ($s.Height - 1) 22; $e.Graphics.DrawPath($pen, $pp); $pp.Dispose(); $pen.Dispose() }.GetNewClosure())
  Set-Round $p 22
  return $p
}

function New-Button($text, $kind = 'soft') {
  $b = New-Object System.Windows.Forms.Button
  $b.Text = $text; $b.FlatStyle = 'Flat'; $b.Cursor = 'Hand'; $b.AutoSize = $false
  $b.FlatAppearance.BorderSize = 0
  $b.Font = Font 10 $true
  if ($kind -eq 'play') {
    $b.BackColor = C (Accent-Hex); $b.ForeColor = Pal 'on'
    $b.Size = New-Object System.Drawing.Size(120, 46)
    Set-Round $b 23
  } else {
    $b.BackColor = Tint (Accent-Hex) 0.18; $b.ForeColor = C (Accent-Hex)
    $b.FlatAppearance.MouseOverBackColor = Tint (Accent-Hex) 0.30
    $b.Size = New-Object System.Drawing.Size(130, 38)
    Set-Round $b 19
  }
  return $b
}

function New-Chip($text, $on) {
  $b = New-Button $text
  $b.AutoSize = $true; $b.AutoSizeMode = 'GrowAndShrink'
  $b.Padding = New-Object System.Windows.Forms.Padding(8, 3, 8, 3)
  $b.BackColor = Pal 'field'; $b.ForeColor = Pal 'text'; $b.FlatAppearance.MouseOverBackColor = Pal 'line'
  if ($on) { $b.BackColor = Tint (Accent-Hex) 0.22; $b.ForeColor = C (Accent-Hex) }
  return $b
}

function New-Round($hex, $on) {

  $b = New-Object System.Windows.Forms.Button

  $b.FlatStyle = 'Flat'; $b.Size = New-Object System.Drawing.Size(38, 38); $b.Cursor = 'Hand'

  $b.BackColor = C $hex

  $b.FlatAppearance.BorderSize = if ($on) { 3 } else { 1 }

  $b.FlatAppearance.BorderColor = if ($on) { Pal 'text' } else { Pal 'line' }

  $path = New-Object System.Drawing.Drawing2D.GraphicsPath

  $path.AddEllipse(0, 0, 37, 37)

  $b.Region = New-Object System.Drawing.Region($path)

  return $b

}

function New-Toggle($checked, $onChange) {

  $t = New-Object System.Windows.Forms.CheckBox

  $t.Appearance = 'Button'; $t.FlatStyle = 'Flat'; $t.Cursor = 'Hand'

  $t.Size = New-Object System.Drawing.Size(64, 30); $t.TextAlign = 'MiddleCenter'; $t.Font = Font 9 $true

  $t.FlatAppearance.BorderSize = 1

  $t.Checked = [bool]$checked

  $t.Tag = $onChange

  $style = {

    param($c)

    if ($c.Checked) { $c.Text = 'On'; $c.BackColor = C (Accent-Hex); $c.ForeColor = Pal 'on'; $c.FlatAppearance.BorderColor = C (Accent-Hex) }

    else { $c.Text = 'Off'; $c.BackColor = Pal 'field'; $c.ForeColor = Pal 'sub'; $c.FlatAppearance.BorderColor = Pal 'line' }

  }

  & $style $t

  $t.Add_CheckedChanged({ param($s, $e) if ($s.Checked) { $s.Text = 'On'; $s.BackColor = C (Accent-Hex); $s.ForeColor = Pal 'on'; $s.FlatAppearance.BorderColor = C (Accent-Hex) } else { $s.Text = 'Off'; $s.BackColor = Pal 'field'; $s.ForeColor = Pal 'sub'; $s.FlatAppearance.BorderColor = Pal 'line' }; & $s.Tag $s.Checked })

  return $t

}

# a slider with its value written on the left; $onChange gets the new integer

function New-Scale($min, $max, $value, $unit, $onChange) {

  $p = New-Object System.Windows.Forms.Panel

  $p.Size = New-Object System.Drawing.Size(360, 40); $p.BackColor = [System.Drawing.Color]::Transparent

  $v = New-Label ("{0}{1}" -f $value, $unit) 10 $true 'text' 0 10

  $v.AutoSize = $false; $v.Size = New-Object System.Drawing.Size(90, 22); $v.TextAlign = 'MiddleRight'

  $p.Controls.Add($v)

  $t = New-Object System.Windows.Forms.TrackBar

  $t.Minimum = $min; $t.Maximum = $max; $t.TickStyle = 'None'; $t.AutoSize = $false

  $t.Value = [Math]::Min($max, [Math]::Max($min, [int]$value))

  $t.Size = New-Object System.Drawing.Size(260, 36); $t.Location = New-Object System.Drawing.Point(98, 2)

  $t.Tag = @($v, $unit, $onChange)

  $t.Add_ValueChanged({ param($s, $e) $s.Tag[0].Text = ("{0}{1}" -f $s.Value, $s.Tag[1]); & $s.Tag[2] $s.Value })

  $p.Controls.Add($t)

  $p.Tag = $t

  return $p

}

function New-Section($text) {

  $l = New-Label $text.ToUpper() 9 $true 'sub'

  $l.Margin = New-Object System.Windows.Forms.Padding(2, 14, 0, 8)

  return $l

}

function New-Page {

  $f = New-Object System.Windows.Forms.FlowLayoutPanel

  $f.Dock = 'Fill'; $f.FlowDirection = 'TopDown'; $f.WrapContents = $false; $f.AutoScroll = $true

  $f.Padding = New-Object System.Windows.Forms.Padding(28, 24, 28, 110)

  $f.BackColor = Pal 'bg'

  try { $f.GetType().GetProperty('DoubleBuffered', [System.Reflection.BindingFlags]'NonPublic,Instance').SetValue($f, $true, $null) } catch { }

  $glow = Glow-Hex

  if ($glow) {

    $col = C $glow

    $bgc = Pal 'bg'

    $f.Add_Paint({ param($s, $e)

      $r = New-Object System.Drawing.Rectangle(0, 0, [Math]::Max(1, $s.ClientSize.Width), 420)

      $top = [System.Drawing.Color]::FromArgb(76, $col.R, $col.G, $col.B)

      $bot = [System.Drawing.Color]::FromArgb(0, $col.R, $col.G, $col.B)

      $br = New-Object System.Drawing.Drawing2D.LinearGradientBrush($r, $top, $bot, 90.0)

      $e.Graphics.FillRectangle($br, $r)

      $br.Dispose()

    }.GetNewClosure())

  }

  $f.Add_Resize({ param($s, $e)

    $w = [Math]::Min(1100, $s.ClientSize.Width - 70)

    foreach ($c in $s.Controls) { if ($c -is [System.Windows.Forms.Panel] -or $c -is [System.Windows.Forms.TableLayoutPanel]) { $c.Width = [Math]::Max(300, $w) } }

    $s.Invalidate()

  })

  return $f

}

function Page-Title($flow, $title, $sub, $back = $false) {

  $head = New-Object System.Windows.Forms.Panel

  $head.Height = 64; $head.Width = 600; $head.BackColor = [System.Drawing.Color]::Transparent

  $head.Margin = New-Object System.Windows.Forms.Padding(0, 0, 0, 6)

  $x = 0

  if ($back) {

    $b = New-Button $ArrowLeft; $b.Width = 44; $b.Height = 44; $b.Location = New-Object System.Drawing.Point(0, 8)

    $b.Font = New-Object System.Drawing.Font('Segoe UI Symbol', [single]12)

    $b.Add_Click({ $script:Page = 'games'; Rebuild })

    $head.Controls.Add($b); $x = 58

  }

  $head.Controls.Add((New-Label $title 22 $true 'text' $x 0))

  $head.Controls.Add((New-Label $sub 10 $false 'sub' ($x + 2) 38))

  $flow.Controls.Add($head)

}

# one setting: title (and a small line under it) on the left, the control on the right; returns the next y

function Add-Row($card, $y, $title, $sub, $control = $null, $below = $false) {

  $card.Controls.Add((New-Label $title 11 $true 'text' 18 $y))

  $h = 36

  if ($sub) {

    $s = New-Label $sub 9 $false 'sub' 18 ($y + 24)

    $s.AutoSize = $false; $s.Size = New-Object System.Drawing.Size(520, 34); $s.AutoEllipsis = $false

    $card.Controls.Add($s); $h = 60

  }

  if ($control) {

    $cw = [Math]::Max($control.Width, $control.PreferredSize.Width)

    $ch = [Math]::Max($control.Height, $control.PreferredSize.Height)

    if ($below) {

      $control.Location = New-Object System.Drawing.Point(18, ($y + $h))

      $card.Controls.Add($control)

      $h += $ch + 8

    } else {

      $control.Anchor = 'Top, Right'

      $control.Location = New-Object System.Drawing.Point(($card.Width - $cw - 18), ($y + [Math]::Max(0, [int](($h - $ch) / 2) - 4)))

      $card.Controls.Add($control)

    }

  }

  return ($y + $h + 8)

}

function Chips-Panel($names, $current, $onPick) {

  $f = New-Object System.Windows.Forms.FlowLayoutPanel

  $f.AutoSize = $true; $f.AutoSizeMode = 'GrowAndShrink'; $f.WrapContents = $false; $f.BackColor = [System.Drawing.Color]::Transparent

  for ($i = 0; $i -lt $names.Count; $i++) {

    $b = New-Chip $names[$i] ($i -eq [int]$current)

    $b.Tag = @($i, $onPick)

    $b.Add_Click({ param($s, $e) & $s.Tag[1] $s.Tag[0] })

    $f.Controls.Add($b)

  }

  return $f

}

function Round-Panel($items, $current, $onPick) {

  $f = New-Object System.Windows.Forms.FlowLayoutPanel

  $f.AutoSize = $true; $f.AutoSizeMode = 'GrowAndShrink'; $f.WrapContents = $false; $f.BackColor = [System.Drawing.Color]::Transparent

  for ($i = 0; $i -lt $items.Count; $i++) {

    $hex = $items[$i]

    $b = New-Round $hex ($i -eq [int]$current)

    $b.Tag = @($i, $onPick)

    $b.Add_Click({ param($s, $e) & $s.Tag[1] $s.Tag[0] })

    $f.Controls.Add($b)

  }

  return $f

}



# ---------------------------------------------------------------- pages

function Games-Page {
  $f = New-Page
  $head = New-Object System.Windows.Forms.Panel
  $head.Height = 84; $head.Width = 600; $head.BackColor = [System.Drawing.Color]::Transparent
  $head.Margin = New-Object System.Windows.Forms.Padding(0, 0, 0, 8)
  $ai = Icon-Image 'app_icon' 64
  if ($ai) { $pb = New-Object System.Windows.Forms.PictureBox; $pb.Size = New-Object System.Drawing.Size(64, 64); $pb.Location = New-Object System.Drawing.Point(0, 8); $pb.Image = $ai; $head.Controls.Add($pb) }
  $tl = New-Label 'WolfCore Engine' 24 $true 'text' 82 6
  $tl.Font = New-Object System.Drawing.Font('Georgia', [single]24, [System.Drawing.FontStyle]::Bold)
  $head.Controls.Add($tl)
  $head.Controls.Add((New-Label 'Return to Castle Wolfenstein on Windows' 10 $false 'sub' 84 50))
  $f.Controls.Add($head)

  $card = New-Card 100
  $tile = New-Object System.Windows.Forms.Panel
  $tile.Size = New-Object System.Drawing.Size(56, 56); $tile.Location = New-Object System.Drawing.Point(18, 22); $tile.BackColor = Pal 'field'
  $fi = Icon-Image 'ic_folder_acc' 28
  if ($fi) { $fp = New-Object System.Windows.Forms.PictureBox; $fp.Size = New-Object System.Drawing.Size(28, 28); $fp.Location = New-Object System.Drawing.Point(14, 14); $fp.Image = $fi; $tile.Controls.Add($fp) }
  Set-Round $tile 16
  $card.Controls.Add($tile)
  $card.Controls.Add((New-Label 'Game data folder' 12 $true 'text' 90 16))
  $pl = New-Label $script:Root 9 $false 'sub' 90 44
  $pl.AutoSize = $false; $pl.Size = New-Object System.Drawing.Size(520, 20); $pl.AutoEllipsis = $true; $pl.Anchor = 'Top, Left, Right'
  $card.Controls.Add($pl)
  $card.Controls.Add((New-Label 'Copy your own RTCW files (pak0.pk3 ...) into the main folder.' 9 $false 'sub' 90 66))
  $ready = Any-Game-Files
  $chip = New-Object System.Windows.Forms.Label
  $chip.Text = $(if ($ready) { 'Ready' } else { 'Missing' }); $chip.Font = Font 9 $true; $chip.TextAlign = 'MiddleCenter'
  $chip.Size = New-Object System.Drawing.Size(80, 30); $chip.BackColor = Pal 'field'
  $chip.ForeColor = $(if ($ready) { C '#4ADE80' } else { C '#F87171' })
  $chip.Anchor = 'Top, Right'; $chip.Location = New-Object System.Drawing.Point(($card.Width - 98), 12)
  Set-Round $chip 15
  $card.Controls.Add($chip)
  $btn = New-Button 'Open folder'
  $btn.Anchor = 'Top, Right'; $btn.Location = New-Object System.Drawing.Point(($card.Width - $btn.Width - 98), 12)
  $btn.Add_Click({ Open-Main })
  $card.Controls.Add($btn)
  $f.Controls.Add($card)

  $note = New-Card 92
  $note.Controls.Add((New-Label 'Network protocol' 10 $true 'accent' 20 12))
  $nt = New-Label $script:Notice 9 $false 'sub' 20 38
  $nt.AutoSize = $false; $nt.Size = New-Object System.Drawing.Size(900, 44); $nt.Anchor = 'Top, Left, Right'
  $note.Controls.Add($nt)
  $f.Controls.Add($note)
  $acc = C (Accent-Hex)
  $note.Add_Paint({ param($s, $e) $e.Graphics.SmoothingMode = 'AntiAlias'; $pen = New-Object System.Drawing.Pen($acc, 2); $pp = Round-Path ($s.Width - 2) ($s.Height - 2) 22; $e.Graphics.DrawPath($pen, $pp); $pp.Dispose(); $pen.Dispose() }.GetNewClosure())

  $f.Controls.Add((New-Section 'Games'))
  foreach ($g in $script:Games) {
    $ok = Has-File 'main' $g.need
    $c = New-Card 124
    $stripe = New-Object System.Windows.Forms.Panel
    $stripe.Dock = 'Top'; $stripe.Height = 4; $stripe.BackColor = C $g.color
    $c.Controls.Add($stripe)
    $ci = Icon-Image ('card_' + $g.key) 88
    if ($ci) { $pic = New-Object System.Windows.Forms.PictureBox; $pic.Size = New-Object System.Drawing.Size(88, 88); $pic.Location = New-Object System.Drawing.Point(20, 22); $pic.Image = $ci; $c.Controls.Add($pic) }
    $c.Controls.Add((New-Label $g.name 14 $true 'text' 126 24))
    $c.Controls.Add((New-Label $g.sub 9 $false 'sub' 128 54))
    $st = New-Label $(if ($ok) { 'READY' } else { 'NEEDS ' + $g.need.ToUpper() }) 9 $true $(if ($ok) { 'accent' } else { 'sub' })
    $st.Location = New-Object System.Drawing.Point(128, 80)
    if (-not $ok) { $st.ForeColor = C '#F87171' }
    $c.Controls.Add($st)
    $play = New-Button 'Play' 'play'
    $play.BackColor = C $g.color; $play.ForeColor = Pal 'on'
    $play.FlatAppearance.MouseOverBackColor = [System.Windows.Forms.ControlPaint]::Light((C $g.color), 0.25)
    $pi = Icon-Image 'ic_play_dark' 20
    if ($pi) { $play.Image = $pi; $play.ImageAlign = 'MiddleLeft'; $play.TextAlign = 'MiddleRight'; $play.Padding = New-Object System.Windows.Forms.Padding(14, 0, 18, 0) }
    $play.Size = New-Object System.Drawing.Size(128, 48); $play.Font = Font 11 $true
    $play.Anchor = 'Top, Right'; $play.Location = New-Object System.Drawing.Point(($c.Width - 128 - 20), 44); $play.Tag = $g.key
    $play.Add_Click({ param($s, $e) Start-Game $s.Tag })
    $c.Controls.Add($play)
    $set = New-Object System.Windows.Forms.Button
    $set.FlatStyle = 'Flat'; $set.Cursor = 'Hand'; $set.Size = New-Object System.Drawing.Size(48, 48)
    $set.BackColor = Pal 'field'; $set.FlatAppearance.BorderSize = 0; $set.FlatAppearance.MouseOverBackColor = Pal 'line'
    $si = Icon-Image 'ic_sliders_acc' 24
    if ($si) { $set.Image = $si; $set.ImageAlign = 'MiddleCenter' } else { $set.Text = $MenuMark }
    $set.Anchor = 'Top, Right'; $set.Location = New-Object System.Drawing.Point(($c.Width - 128 - 20 - 58), 44); $set.Tag = $g.key
    Set-Round $set 24
    $set.Add_Click({ param($s, $e) $script:Page = 'game:' + $s.Tag; Rebuild })
    $c.Controls.Add($set)
    $f.Controls.Add($c)
  }
  $script:StatusLabel = New-Label $script:StatusText 9 $false 'sub'
  $f.Controls.Add($script:StatusLabel)
  return $f
}

function Game-Page($g) {

  $key = $g.key

  $f = New-Page

  Page-Title $f $g.title ("Settings for this game only ({0})" -f $key) $true



  $f.Controls.Add((New-Section 'Video'))

  $card = New-Card 400

  $y = 14

  $t = New-Toggle (GetG $key 'showfps' $false) ({ param($v) SetG $key 'showfps' $v }.GetNewClosure())

  $y = Add-Row $card $y 'Show FPS counter' $null $t

  $fps = [int](GetG $key 'fps' 0)

  $row = New-Object System.Windows.Forms.Panel

  $row.Size = New-Object System.Drawing.Size(520, 40); $row.BackColor = [System.Drawing.Color]::Transparent

  $sc = New-Scale 30 333 $(if ($fps -gt 0) { $fps } else { 60 }) ' FPS' ({ param($v) SetG $key 'fps' $v }.GetNewClosure())

  $sc.Left = 160; $sc.Enabled = ($fps -gt 0)

  $auto = New-Toggle ($fps -eq 0) ({ param($v) if ($v) { SetG $key 'fps' 0 } else { SetG $key 'fps' $sc.Tag.Value }; $sc.Enabled = (-not $v) }.GetNewClosure())

  $lab = New-Label 'Engine default' 9 $false 'sub' 0 8

  $auto.Left = 92; $auto.Top = 5

  $row.Controls.Add($lab); $row.Controls.Add($auto); $row.Controls.Add($sc)

  $row.Width = 160 + $sc.Width

  $y = Add-Row $card $y 'FPS limit' 'A steady 30 or 60 usually feels smoother than a higher number the computer cannot hold.' $row

  $y = Add-Row $card $y 'Field of view' $null (New-Scale 70 120 (GetG $key 'fov' 90) ([string][char]0x00B0) ({ param($v) SetG $key 'fov' $v }.GetNewClosure()))

  $chips = Chips-Panel $script:DetailNames (GetG $key 'detail' 0) ({ param($i) SetG $key 'detail' $i; Rebuild }.GetNewClosure())

  $y = Add-Row $card $y 'Texture detail' $null $chips

  $card.Height = $y + 6

  $f.Controls.Add($card)



  $f.Controls.Add((New-Section 'Sound'))

  $card = New-Card 160

  $y = 14

  $y = Add-Row $card $y 'Sound volume' $null (New-Scale 0 100 (GetG $key 'vol' 100) ' %' ({ param($v) SetG $key 'vol' $v }.GetNewClosure()))

  $y = Add-Row $card $y 'Music volume' $null (New-Scale 0 100 (GetG $key 'music' 60) ' %' ({ param($v) SetG $key 'music' $v }.GetNewClosure()))

  $card.Height = $y + 6

  $f.Controls.Add($card)



  $f.Controls.Add((New-Section 'Advanced'))

  $card = New-Card 120

  $card.Controls.Add((New-Label 'Startup commands' 11 $true 'text' 18 14))

  $tb = New-Object System.Windows.Forms.TextBox

  $tb.Text = [string](GetG $key 'startup' ''); $tb.Location = New-Object System.Drawing.Point(18, 42); $tb.Width = 520

  $tb.Anchor = 'Top, Left, Right'

  $tb.BackColor = Pal 'field'; $tb.ForeColor = Pal 'text'; $tb.BorderStyle = 'FixedSingle'

  $tb.Tag = $key

  $tb.Add_TextChanged({ param($s, $e) SetG $s.Tag 'startup' $s.Text })

  $card.Controls.Add($tb)

  $card.Controls.Add((New-Label 'Engine commands that run each time this game starts, for example +set cg_gibs 0' 9 $false 'sub' 18 76))

  $f.Controls.Add($card)

  return $f

}



function Settings-Page {

  $f = New-Page

  Page-Title $f 'Settings' 'Controls, game data and the look of the app'



  # ---- touch controls: the same options as the Android app, off by default on a PC

  $f.Controls.Add((New-Section 'Touch controls'))

  $card = New-Card 400

  $y = 14

  $opts = New-Object System.Windows.Forms.Panel

  $opts.Width = 600; $opts.Anchor = 'Top, Left, Right'; $opts.BackColor = [System.Drawing.Color]::Transparent

  $master = New-Toggle (Get-Opt 'touch' $false) ({ param($v) Set-Opt 'touch' $v; $opts.Enabled = $v }.GetNewClosure())

  $y = Add-Row $card $y 'On-screen touch controls' 'For touchscreens. Off by default on a PC. The choices below are saved with your settings.' $master

  $opts.Location = New-Object System.Drawing.Point(0, $y)

  $oy = 0

  $oy = Add-Row $opts $oy 'Button opacity' $null (New-Scale 15 100 (Get-Opt 'opacity' 70) ' %' { param($v) Set-Opt 'opacity' $v })

  $oy = Add-Row $opts $oy 'Vibration' 'A short tick when you press a button' (New-Toggle (Get-Opt 'vibration' $true) { param($v) Set-Opt 'vibration' $v })

  $oy = Add-Row $opts $oy 'Move control' $null (Chips-Panel $script:MoveNames (Get-Opt 'move' 0) { param($i) Set-Opt 'move' $i; Rebuild }) $true

  $oy = Add-Row $opts $oy 'Look control' $null (Chips-Panel $script:LookNames (Get-Opt 'look' 0) { param($i) Set-Opt 'look' $i; Rebuild }) $true

  $oy = Add-Row $opts $oy 'Invert look (Y axis)' $null (New-Toggle (Get-Opt 'invert' $false) { param($v) Set-Opt 'invert' $v })

  $opts.Height = $oy

  $opts.Enabled = [bool](Get-Opt 'touch' $false)

  $card.Controls.Add($opts)

  $card.Height = $y + $oy + 6

  $f.Controls.Add($card)



  # ---- display (a desktop has windows)

  $f.Controls.Add((New-Section 'Display'))

  $card = New-Card 150

  $y = 14

  $y = Add-Row $card $y 'Fullscreen (desktop size)' $null (New-Toggle (Get-Opt 'fullscreen' $true) { param($v) Set-Opt 'fullscreen' $v })

  $tb = New-Object System.Windows.Forms.TextBox

  $tb.Width = 110; $tb.Text = [string](Get-Opt 'size' '1280x720')

  $tb.BackColor = Pal 'field'; $tb.ForeColor = Pal 'text'; $tb.BorderStyle = 'FixedSingle'

  $tb.Add_TextChanged({ param($s, $e) Set-Opt 'size' $s.Text })

  $y = Add-Row $card $y 'Window size' 'Used when fullscreen is off, for example 1280x720.' $tb

  $card.Height = $y + 6

  $f.Controls.Add($card)



  # ---- game data

  $f.Controls.Add((New-Section 'Game data'))

  $card = New-Card 100

  $state = if (Any-Game-Files) { 'Game files found' } else { 'Game files not found' }

  $btn = New-Button 'Open folder'

  $btn.Add_Click({ Open-Main })

  $y = Add-Row $card 14 'Game data location' ("{0}`n{1} (put the .pk3 files in the main folder)" -f $script:Root, $state) $btn

  $card.Height = $y + 6

  $f.Controls.Add($card)



  # ---- system

  $f.Controls.Add((New-Section 'System'))

  $card = New-Card 80

  $b = New-Button 'Add shortcut'; $b.Add_Click({ Add-Shortcut })

  $y = Add-Row $card 14 'Start menu' 'Adds WolfCore Engine to your Start menu.' $b

  $card.Height = $y + 6

  $f.Controls.Add($card)



  # ---- support

  $f.Controls.Add((New-Section 'Support'))

  $card = New-Card 300

  $y = 14

  $b = New-Button 'Show'; $b.Add_Click({ Show-Log })

  $y = Add-Row $card $y 'Crash logs' 'One engine.log with everything the last game printed' $b

  $b = New-Button 'Reset'; $b.Add_Click({ Reset-Config })

  $y = Add-Row $card $y 'Reset game config' 'Use this if the game shows a black screen. Deletes the saved engine settings, keeps your saves and launcher settings.' $b

  $b = New-Button 'Open'; $b.Add_Click({ Start-Process $script:Repo })

  $y = Add-Row $card $y 'Project Page' 'Source code, releases and bug reports on GitHub' $b

  $b = New-Button 'Open'; $b.Add_Click({ Start-Process 'https://github.com/SSXL-Dev' })

  $y = Add-Row $card $y ('WolfCore Engine ' + $script:Version) 'Developed by SSXL-Dev' $b

  $card.Height = $y + 6

  $f.Controls.Add($card)

  return $f

}



function Guide-Page {
  $f = New-Page
  Page-Title $f 'Guide' 'How to get the game and start playing'
  $main = Join-Path $script:Root 'main'
  $stores = @(@('Steam', 'store.steampowered.com', 'https://store.steampowered.com/app/9010/Return_to_Castle_Wolfenstein/', 'store_steam'), @('GOG', 'gog.com', 'https://www.gog.com/en/game/return_to_castle_wolfenstein', 'store_gog'))
  $steps = @(
    @('Get the game', 'WolfCore Engine does not contain any game data. You need your own copy of Return to Castle Wolfenstein from one of these stores:'),
    @('Install it on a PC', 'Install the game with Steam or GOG, then open its install folder. The files you need are in its main folder.'),
    @('Copy the .pk3 files', "Copy them into the main folder next to this launcher:`n$main`npak0.pk3 and sp_pak1 to sp_pak4 (single player), mp_pak0 to mp_pak5 (multiplayer)."),
    @('Check the cards', 'In Games, a card says READY when its files are found. If a file is missing, the card names it.'),
    @('Co-op', 'Co-op uses the RTCW 1.41 files. Its own data is included and is put in the coopmain folder when needed.'),
    @('Playing together', $script:Notice))
  $n = 1
  foreach ($s in $steps) {
    $h = if ($n -eq 1) { 200 } else { 96 }
    $card = New-Card $h
    $num = New-Label ([string]$n) 11 $true 'accent' 0 0
    $num.AutoSize = $false; $num.Size = New-Object System.Drawing.Size(40, 40); $num.TextAlign = 'MiddleCenter'
    $num.Location = New-Object System.Drawing.Point(18, 18); $num.BackColor = Tint (Accent-Hex) 0.20
    Set-Round $num 20
    $card.Controls.Add($num)
    $card.Controls.Add((New-Label $s[0] 11 $true 'text' 74 12))
    $d = New-Label $s[1] 9 $false 'sub' 74 38
    $d.AutoSize = $false; $d.Size = New-Object System.Drawing.Size(860, 52); $d.Anchor = 'Top, Left, Right'
    $card.Controls.Add($d)
    if ($n -eq 1) {
      $x = 74
      foreach ($st in $stores) {
        $b = New-Object System.Windows.Forms.Button
        $b.FlatStyle = 'Flat'; $b.Cursor = 'Hand'; $b.Size = New-Object System.Drawing.Size(300, 64); $b.Location = New-Object System.Drawing.Point($x, 112)
        $b.BackColor = Pal 'field'; $b.ForeColor = Pal 'text'; $b.FlatAppearance.BorderSize = 0; $b.FlatAppearance.MouseOverBackColor = Pal 'line'
        $b.Text = $st[0] + "`n" + $st[1]; $b.Font = Font 11 $true; $b.TextAlign = 'MiddleLeft'
        $si = Icon-Image $st[3] 44
        if ($si) { $b.Image = $si; $b.ImageAlign = 'MiddleLeft'; $b.TextImageRelation = 'ImageBeforeText'; $b.Padding = New-Object System.Windows.Forms.Padding(10, 0, 40, 0) }
        $arrow = Icon-Image 'ic_play_acc' 18
        if ($arrow) { $b.Add_Paint({ param($s2, $e) $e.Graphics.DrawImage($arrow, $s2.Width - 36, [int](($s2.Height - 18) / 2)) }.GetNewClosure()) }
        $b.Tag = $st[2]
        $b.Add_Click({ param($s2, $e) Start-Process $s2.Tag })
        Set-Round $b 18
        $card.Controls.Add($b)
        $x += 312
      }
    }
    $f.Controls.Add($card)
    $n++
  }
  return $f
}

# ---------------------------------------------------------------- actions

$script:StatusText = ''

$script:Proc = $null



function Open-Main {

  $m = Join-Path $script:Root 'main'

  New-Item -ItemType Directory -Force -Path $m | Out-Null

  Start-Process explorer.exe $m

}



function Game-Args($key) {
  # only values you changed are passed, so what you set in the game menus stays
  $inv = [System.Globalization.CultureInfo]::InvariantCulture
  $a = @()
  $fps = [int](GetG $key 'fps' 0)
  if ($fps -gt 0) { $a += "+set com_maxfps $fps" }
  if ($script:Conf.ContainsKey("${key}_showfps")) { $a += ('+set cg_drawFPS ' + $(if (GetG $key 'showfps' $false) { '1' } else { '0' })) }
  if ($script:Conf.ContainsKey("${key}_fov")) { $a += ('+set cg_fov ' + [int](GetG $key 'fov' 90)) }
  if ($script:Conf.ContainsKey("${key}_detail")) { $a += ('+set r_picmip ' + [int](GetG $key 'detail' 0)) }
  if ($script:Conf.ContainsKey("${key}_vol")) { $a += ('+set s_volume ' + ([int](GetG $key 'vol' 100) / 100.0).ToString('0.00', $inv)) }
  if ($script:Conf.ContainsKey("${key}_music")) { $a += ('+set s_musicvolume ' + ([int](GetG $key 'music' 60) / 100.0).ToString('0.00', $inv)) }
  return $a
}

# ---------------------------------------------------------------- Servers button over the game (multiplayer and co-op)
# The engine writes "menu" or "game" to bridge\state and runs one "connect" line from bridge\cmd (see scripts/wolfcore_bridge.py).
Add-Type -ReferencedAssemblies System.Windows.Forms -TypeDefinition @'
using System.Windows.Forms;
public class WcFloatForm : Form {
  protected override bool ShowWithoutActivation { get { return true; } }
  protected override CreateParams CreateParams {
    get { CreateParams p = base.CreateParams; p.ExStyle |= 0x08000000 | 0x00000080; return p; }
  }
}
'@
$script:Bridge = Join-Path $script:ConfDir 'bridge'
$script:SrvForm = $null; $script:SrvDialog = $null; $script:BrTimer = $null; $script:BrKey = 'mp'
$script:ScanUdp = $null; $script:ScanTimer = $null; $script:ScanSeen = @{}; $script:ScanN = 0

function Recent-Servers { return @(([string](Get-Opt 'recent_servers' '')).Split(' ', [System.StringSplitOptions]::RemoveEmptyEntries)) }
function Clean-Address($raw) { return [regex]::Replace(([string]$raw).Trim(), '[^A-Za-z0-9.:_\-\[\]]', '') }
function Long-To-Ip([long]$n) { $a = [int]([math]::Floor($n / 16777216) % 256); $b = [int]([math]::Floor($n / 65536) % 256); $c = [int]([math]::Floor($n / 256) % 256); $d = [int]($n % 256); return "$a.$b.$c.$d" }

function Send-Connect($addr) {
  try { [System.IO.File]::WriteAllText((Join-Path $script:Bridge 'cmd'), "connect $addr`n") } catch { return }
  $keep = @($addr) + @(Recent-Servers | Where-Object { $_ -ne $addr })
  Set-Opt 'recent_servers' ((@($keep | Select-Object -First 5)) -join ' ')
}

# every address a server could answer from: the broadcast addresses and the hosts of the local subnets (like the Android app)
function Server-Targets {
  $t = New-Object System.Collections.ArrayList
  foreach ($p in 27960..27963) { [void]$t.Add(@('255.255.255.255', $p)) }
  try {
    foreach ($ni in [System.Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) {
      if ($ni.OperationalStatus -ne 'Up' -or $ni.NetworkInterfaceType -eq 'Loopback') { continue }
      foreach ($ua in $ni.GetIPProperties().UnicastAddresses) {
        if ($ua.Address.AddressFamily -ne 'InterNetwork') { continue }
        $ip = $ua.Address.GetAddressBytes(); $mk = $ua.IPv4Mask.GetAddressBytes()
        $me = [long]$ip[0] * 16777216 + [long]$ip[1] * 65536 + [long]$ip[2] * 256 + [long]$ip[3]
        $pre = 0
        foreach ($b in $mk) { $pre += @([Convert]::ToString([int]$b, 2).ToCharArray() | Where-Object { $_ -eq '1' }).Count }
        if ($pre -lt 24) { $pre = 24 }
        if ($pre -gt 30) { continue }
        $size = [long][math]::Pow(2, 32 - $pre)
        $net = $me - ($me % $size)
        foreach ($p in 27960..27963) { [void]$t.Add(@((Long-To-Ip ($net + $size - 1)), $p)) }
        for ($h = 1; $h -lt $size - 1; $h++) {
          if (($net + $h) -eq $me) { continue }
          [void]$t.Add(@((Long-To-Ip ($net + $h)), 27960)); [void]$t.Add(@((Long-To-Ip ($net + $h)), 27961))
        }
      }
    }
  } catch { }
  return $t
}

function My-Addresses {
  $out = @()
  try {
    foreach ($ni in [System.Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) {
      if ($ni.OperationalStatus -ne 'Up' -or $ni.NetworkInterfaceType -eq 'Loopback') { continue }
      foreach ($ua in $ni.GetIPProperties().UnicastAddresses) { if ($ua.Address.AddressFamily -eq 'InterNetwork') { $out += $ua.Address.ToString() } }
    }
  } catch { }
  return $out
}

function Parse-Info($data, $ep) {
  if ($data.Length -lt 20 -or $data[0] -ne 255 -or $data[1] -ne 255 -or $data[2] -ne 255 -or $data[3] -ne 255) { return $null }
  $s = [System.Text.Encoding]::GetEncoding(28591).GetString($data, 4, $data.Length - 4)
  if (-not $s.StartsWith('infoResponse')) { return $null }
  $nl = $s.IndexOf("`n"); if ($nl -lt 0) { return $null }
  $kv = $s.Substring($nl + 1).Split('\')
  $m = @{}
  for ($i = 1; $i + 1 -lt $kv.Length; $i += 2) { $m[$kv[$i].ToLower()] = $kv[$i + 1] }
  $mx = 0; $cl = 0
  if ($m.ContainsKey('sv_maxclients')) { [void][int]::TryParse($m['sv_maxclients'], [ref]$mx) } elseif ($m.ContainsKey('maxclients')) { [void][int]::TryParse($m['maxclients'], [ref]$mx) }
  if ($m.ContainsKey('clients')) { [void][int]::TryParse($m['clients'], [ref]$cl) }
  $hn = ''; if ($m.ContainsKey('hostname')) { $hn = $m['hostname'] }
  $mp = ''; if ($m.ContainsKey('mapname')) { $mp = $m['mapname'] }
  return @{ address = ('{0}:{1}' -f $ep.Address, $ep.Port); name = $hn; map = $mp; clients = $cl; max = $mx }
}

function Stop-Scan {
  if ($script:ScanTimer) { $script:ScanTimer.Stop(); $script:ScanTimer.Dispose(); $script:ScanTimer = $null }
  if ($script:ScanUdp) { try { $script:ScanUdp.Close() } catch { }; $script:ScanUdp = $null }
}

function Join-Server($raw) {
  $a = Clean-Address $raw
  if (-not $a) { $script:SrvStatus.Text = 'WRITE AN ADDRESS FIRST'; return }
  Send-Connect $a
  $script:SrvDialog.Close()
}

function Server-Item($title, $sub, $addr, $y) {
  $b = New-Object System.Windows.Forms.Button
  $b.FlatStyle = 'Flat'; $b.Cursor = 'Hand'; $b.Size = New-Object System.Drawing.Size(420, 50); $b.TextAlign = 'MiddleLeft'
  $b.BackColor = Pal 'field'; $b.ForeColor = Pal 'text'; $b.FlatAppearance.BorderColor = Pal 'line'; $b.FlatAppearance.BorderSize = 1
  $b.Font = Font 9 $true; $b.Text = $title + "`n" + $sub; $b.Tag = $addr
  $b.Add_Click({ param($s, $e) Join-Server $s.Tag })
  return $b
}

function Scan-Tick {
  $u = $script:ScanUdp
  if ($u) {
    try {
      while ($u.Available -gt 0) {
        $ep = New-Object System.Net.IPEndPoint([System.Net.IPAddress]::Any, 0)
        $data = $u.Receive([ref]$ep)
        $f = Parse-Info $data $ep
        if ($f -and -not $script:ScanSeen.ContainsKey($f.address)) {
          $script:ScanSeen[$f.address] = 1; $script:ScanN++
          $title = if ($f.name) { $f.name } else { $f.address }
          $sub = ($(if ($f.map) { $f.map + '  -  ' } else { '' })) + $f.clients + '/' + $f.max + '  -  ' + $f.address
          $script:SrvList.Controls.Add((Server-Item $title $sub $f.address 0))
        }
      }
    } catch { }
  }
  if ((Get-Date) -gt $script:ScanEnd) {
    Stop-Scan
    $script:SrvStatus.Text = 'ON THIS NETWORK  -  ' + $(if ($script:ScanN -eq 0) { 'nobody found' } else { "$($script:ScanN) found" })
  }
}

function Start-Scan {
  $script:ScanN = 0; $script:ScanSeen = @{}
  $script:SrvStatus.Text = 'ON THIS NETWORK  -  searching...'
  try {
    $u = New-Object System.Net.Sockets.UdpClient(0)
    $u.EnableBroadcast = $true
    try { [void]$u.Client.IOControl(-1744830452, [byte[]](0, 0, 0, 0), $null) } catch { }   # ignore "port closed" replies on Windows
    $ask = [byte[]]((255, 255, 255, 255) + [System.Text.Encoding]::GetEncoding(28591).GetBytes('getinfo wolfcore'))
    foreach ($t in (Server-Targets)) { try { [void]$u.Send($ask, $ask.Length, [string]$t[0], [int]$t[1]) } catch { } }
    $script:ScanUdp = $u
  } catch { $script:SrvStatus.Text = 'ON THIS NETWORK  -  the search could not start'; return }
  $script:ScanEnd = (Get-Date).AddSeconds(2.5)
  $tm = New-Object System.Windows.Forms.Timer
  $tm.Interval = 120
  $tm.Add_Tick({ Scan-Tick })
  $script:ScanTimer = $tm; $tm.Start()
}

function Show-Servers {
  if ($script:SrvDialog -and -not $script:SrvDialog.IsDisposed) { $script:SrvDialog.Activate(); return }
  $g = $script:Games | Where-Object { $_.key -eq $script:BrKey }
  $d = New-Object System.Windows.Forms.Form
  $d.Text = 'Servers'; $d.ClientSize = New-Object System.Drawing.Size(460, 640); $d.StartPosition = 'CenterScreen'
  $d.TopMost = $true; $d.FormBorderStyle = 'FixedDialog'; $d.MaximizeBox = $false; $d.MinimizeBox = $false
  $d.BackColor = Pal 'bg'; $d.ForeColor = Pal 'text'; $d.Font = Font 10 $false
  $d.Controls.Add((New-Label 'Servers' 20 $true 'text' 20 14))
  $d.Controls.Add((New-Label 'Join a game from the menu' 9 $false 'sub' 22 52))
  $d.Controls.Add((New-Label 'JOIN BY ADDRESS' 8 $true 'sub' 22 88))
  $box = New-Object System.Windows.Forms.TextBox
  $box.Location = New-Object System.Drawing.Point(20, 112); $box.Width = 290; $box.Font = Font 11 $false
  $box.BackColor = Pal 'field'; $box.ForeColor = Pal 'text'; $box.BorderStyle = 'FixedSingle'
  $rec = @(Recent-Servers); if ($rec.Count -gt 0) { $box.Text = $rec[0] }
  $script:SrvBox = $box
  $d.Controls.Add($box)
  $go = New-Button 'Join' 'play'; $go.BackColor = C $g.color; $go.Location = New-Object System.Drawing.Point(324, 108); $go.Size = New-Object System.Drawing.Size(116, 36)
  $go.Add_Click({ Join-Server $script:SrvBox.Text })
  $d.Controls.Add($go)
  $d.AcceptButton = $go
  $mine = @(My-Addresses)
  if ($mine.Count -gt 0) { $d.Controls.Add((New-Label ('Your address: ' + ($mine -join ', ') + '  (port 27960 unless you changed it)') 8 $false 'sub' 22 154)) }
  $st = New-Label 'ON THIS NETWORK' 8 $true 'sub' 22 188
  $script:SrvStatus = $st
  $d.Controls.Add($st)
  $lst = New-Object System.Windows.Forms.FlowLayoutPanel
  $lst.Location = New-Object System.Drawing.Point(20, 212); $lst.Size = New-Object System.Drawing.Size(440, 260)
  $lst.FlowDirection = 'TopDown'; $lst.WrapContents = $false; $lst.AutoScroll = $true; $lst.BackColor = Pal 'bg'
  $script:SrvList = $lst
  $d.Controls.Add($lst)
  if ($rec.Count -gt 0) {
    $d.Controls.Add((New-Label 'RECENT' 8 $true 'sub' 22 482))
    $y = 506
    foreach ($r in ($rec | Select-Object -First 3)) {
      $b = Server-Item $r 'Joined before' $r 0; $b.Location = New-Object System.Drawing.Point(20, $y); $b.Height = 36; $y += 42
      $d.Controls.Add($b)
    }
  }
  $d.Add_FormClosed({ Stop-Scan; $script:SrvDialog = $null })
  $script:SrvDialog = $d
  $d.Show()
  Start-Scan
}

function Bridge-Poll {
  if (-not $script:SrvForm) { return }
  $menu = $false
  try { $menu = ([System.IO.File]::ReadAllText((Join-Path $script:Bridge 'state')).Trim() -eq 'menu') } catch { }
  if ($menu) {
    if (-not $script:SrvForm.Visible) {
      $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
      $script:SrvForm.Location = New-Object System.Drawing.Point(($b.X + [int](($b.Width - $script:SrvForm.Width) / 2)), ($b.Y + 10))
      $script:SrvForm.Show()
    }
  } elseif ($script:SrvForm.Visible) { $script:SrvForm.Hide() }
}

function Bridge-Open($key) {
  $script:BrKey = $key
  New-Item -ItemType Directory -Force -Path $script:Bridge | Out-Null
  foreach ($n in 'state', 'cmd') { Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $script:Bridge $n) }
  $env:WOLFCORE_BRIDGE = $script:Bridge
  $g = $script:Games | Where-Object { $_.key -eq $key }
  $f = New-Object WcFloatForm
  $f.FormBorderStyle = 'None'; $f.TopMost = $true; $f.ShowInTaskbar = $false; $f.StartPosition = 'Manual'
  $f.Size = New-Object System.Drawing.Size(150, 44); $f.BackColor = C $g.color
  $gp = New-Object System.Drawing.Drawing2D.GraphicsPath
  $gp.AddArc(0, 0, 44, 44, 180, 90); $gp.AddArc(106, 0, 44, 44, 270, 90); $gp.AddArc(106, 0, 44, 44, 0, 90); $gp.AddArc(0, 0, 44, 44, 90, 90); $gp.CloseFigure()
  $f.Region = New-Object System.Drawing.Region($gp)
  $b = New-Object System.Windows.Forms.Button
  $b.Dock = 'Fill'; $b.FlatStyle = 'Flat'; $b.FlatAppearance.BorderSize = 0; $b.Cursor = 'Hand'
  $b.BackColor = C $g.color; $b.ForeColor = Pal 'on'; $b.Font = Font 11 $true; $b.Text = 'Servers'
  $b.Add_Click({ Show-Servers })
  $f.Controls.Add($b)
  $script:SrvForm = $f
  $tm = New-Object System.Windows.Forms.Timer
  $tm.Interval = 400
  $tm.Add_Tick({ Bridge-Poll })
  $script:BrTimer = $tm; $tm.Start()
}

function Bridge-Close {
  if ($script:BrTimer) { $script:BrTimer.Stop(); $script:BrTimer.Dispose(); $script:BrTimer = $null }
  if ($script:SrvDialog -and -not $script:SrvDialog.IsDisposed) { $script:SrvDialog.Close() }
  if ($script:SrvForm) { $script:SrvForm.Close(); $script:SrvForm.Dispose(); $script:SrvForm = $null }
  Remove-Item Env:WOLFCORE_BRIDGE -ErrorAction SilentlyContinue
}

function Start-Game($key) {

  if ($script:Proc -and -not $script:Proc.HasExited) { [void][System.Windows.Forms.MessageBox]::Show('A game is already running.', 'WolfCore Engine'); return }

  $g = $script:Games | Where-Object { $_.key -eq $key }

  if (-not (Has-File 'main' $g.need)) {

    [void][System.Windows.Forms.MessageBox]::Show("$($g.need) is missing.`nCopy your own RTCW game files into:`n$(Join-Path $script:Root 'main')", 'WolfCore Engine')

    return

  }

  $a = @()

  if (Get-Opt 'fullscreen' $true) { $a += '+set r_fullscreen 1 +set r_mode -2' }

  else {

    $parts = ([string](Get-Opt 'size' '1280x720')).ToLower().Split('x')

    if ($parts.Count -ne 2 -or $parts[0].Trim() -notmatch '^\d+$' -or $parts[1].Trim() -notmatch '^\d+$') { $parts = @('1280', '720') }

    $a += "+set r_fullscreen 0 +set r_mode -1 +set r_customwidth $($parts[0].Trim()) +set r_customheight $($parts[1].Trim())"

  }

  $a += (Game-Args $key)

  $extra = [string](GetG $key 'startup' '')

  if ($extra) { $a += $extra }

  New-Item -ItemType Directory -Force -Path $script:ConfDir | Out-Null

  $cmd = "/c `"`"$script:Starter`" $key $($a -join ' ') > `"$script:Log`" 2>&1`""

  if ($key -ne 'sp') { Bridge-Open $key } else { Remove-Item Env:WOLFCORE_BRIDGE -ErrorAction SilentlyContinue }
  $script:Proc = Start-Process -FilePath 'cmd.exe' -ArgumentList $cmd -WorkingDirectory $script:Root -WindowStyle Hidden -PassThru

  $script:StatusText = 'Running...'

  if ($script:StatusLabel) { $script:StatusLabel.Text = $script:StatusText }

  $script:Form.Opacity = 0; $script:Form.WindowState = 'Minimized'   # hidden while the game runs; the timer brings it back

  $script:Timer.Start()

}



function Add-Shortcut {

  try {

    $dir = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs'

    $sh = New-Object -ComObject WScript.Shell

    $lnk = $sh.CreateShortcut((Join-Path $dir 'WolfCore Engine.lnk'))

    $exe = Join-Path $script:Root 'WolfCore-Engine.exe'

    if (-not (Test-Path $exe)) { $exe = Join-Path $script:Root 'WolfCore-Engine.bat' }

    $lnk.TargetPath = $exe

    $lnk.WorkingDirectory = $script:Root

    $lnk.Description = 'Return to Castle Wolfenstein: single player, multiplayer and co-op'

    $lnk.Save()

    [void][System.Windows.Forms.MessageBox]::Show('Done. Look for WolfCore Engine in your Start menu.', 'WolfCore Engine')

  } catch {

    [void][System.Windows.Forms.MessageBox]::Show("Could not add the shortcut: $_", 'WolfCore Engine')

  }

}



function Show-Log {

  $text = 'No log yet.' + "`r`n`r`nExpected file:`r`n" + $script:Log

  if (Test-Path $script:Log) { $text = (Get-Content $script:Log -Tail 400 -ErrorAction SilentlyContinue) -join "`r`n" }

  $d = New-Object System.Windows.Forms.Form

  $d.Text = 'engine.log'; $d.Size = New-Object System.Drawing.Size(860, 520); $d.StartPosition = 'CenterParent'

  $d.BackColor = Pal 'bg'

  $tb = New-Object System.Windows.Forms.TextBox

  $tb.Multiline = $true; $tb.ReadOnly = $true; $tb.ScrollBars = 'Both'; $tb.WordWrap = $false

  $tb.Font = New-Object System.Drawing.Font('Consolas', [single]9); $tb.Text = $text

  $tb.BackColor = Pal 'field'; $tb.ForeColor = Pal 'text'; $tb.Dock = 'Fill'

  $bar = New-Object System.Windows.Forms.FlowLayoutPanel

  $bar.Dock = 'Bottom'; $bar.Height = 50; $bar.FlowDirection = 'RightToLeft'; $bar.Padding = New-Object System.Windows.Forms.Padding(10)

  $close = New-Button 'Close'; $close.Add_Click({ $d.Close() }.GetNewClosure())

  $copy = New-Button 'Copy'; $copy.Add_Click({ [System.Windows.Forms.Clipboard]::SetText($tb.Text) }.GetNewClosure())

  $bar.Controls.Add($close); $bar.Controls.Add($copy)

  $d.Controls.Add($tb); $d.Controls.Add($bar)

  [void]$d.ShowDialog($script:Form)

}



function Reset-Config {

  $r = [System.Windows.Forms.MessageBox]::Show("The engine's saved settings are deleted and recreated on the next start. Saves are kept.", 'Reset game config?', 'OKCancel', 'Question')

  if ($r -ne 'OK') { return }

  $n = 0

  $bases = @($script:Root, (Join-Path $env:APPDATA 'RTCW'), (Join-Path $env:LOCALAPPDATA 'RTCW'), (Join-Path (Join-Path $env:USERPROFILE 'Documents') 'RTCW'))

  foreach ($b in $bases) {

    foreach ($folder in @('main', 'coopmain')) {

      Get-ChildItem -Path (Join-Path (Join-Path $b $folder) 'wolfconfig*.cfg') -ErrorAction SilentlyContinue | ForEach-Object {

        try { Remove-Item $_.FullName -Force -ErrorAction Stop; $n++ } catch { }

      }

    }

  }

  [void][System.Windows.Forms.MessageBox]::Show("$n files removed", 'WolfCore Engine')

}



# ---------------------------------------------------------------- window

function Nav-Button($icon, $page, $x) {
  $cur = if ($script:Page.StartsWith('game:')) { 'games' } else { $script:Page }
  $active = ($page -eq $cur)
  $b = New-Object System.Windows.Forms.Button
  $b.FlatStyle = 'Flat'; $b.Cursor = 'Hand'; $b.FlatAppearance.BorderSize = 0
  $b.Size = New-Object System.Drawing.Size(96, 50); $b.Location = New-Object System.Drawing.Point($x, 9)
  $b.BackColor = if ($active) { Tint (Accent-Hex) 0.22 } else { Pal 'card' }
  $b.FlatAppearance.MouseOverBackColor = if ($active) { Tint (Accent-Hex) 0.30 } else { Pal 'field' }
  $im = Icon-Image ($icon + $(if ($active) { '_acc' } else { '_sub' })) 28
  if ($im) { $b.Image = $im; $b.ImageAlign = 'MiddleCenter' }
  $b.Tag = $page
  $b.Add_Click({ param($s, $e) $script:Page = $s.Tag; Rebuild })
  Set-Round $b 25
  return $b
}

function Rebuild {

  $form = $script:Form

  $form.SuspendLayout()

  foreach ($c in @($form.Controls)) { $form.Controls.Remove($c); $c.Dispose() }

  $form.BackColor = Pal 'bg'



  if ($script:Page.StartsWith('game:')) {

    $k = $script:Page.Substring(5)

    $content = Game-Page ($script:Games | Where-Object { $_.key -eq $k })

  } elseif ($script:Page -eq 'settings') { $content = Settings-Page }

  elseif ($script:Page -eq 'guide') { $content = Guide-Page }

  else { $content = Games-Page }

  $form.Controls.Add($content)



  $bar = New-Object System.Windows.Forms.Panel
  $bar.Size = New-Object System.Drawing.Size(336, 68); $bar.BackColor = Pal 'card'
  $bar.Anchor = 'Bottom'
  $bar.Location = New-Object System.Drawing.Point([int](($form.ClientSize.Width - 336) / 2), ($form.ClientSize.Height - 68 - 22))
  $barLine = Pal 'line'
  $bar.Add_Paint({ param($s, $e) $e.Graphics.SmoothingMode = 'AntiAlias'; $pen = New-Object System.Drawing.Pen($barLine); $pp = Round-Path ($s.Width - 1) ($s.Height - 1) 34; $e.Graphics.DrawPath($pen, $pp); $pp.Dispose(); $pen.Dispose() }.GetNewClosure())
  Set-Round $bar 34
  $bar.Controls.Add((Nav-Button 'ic_play' 'games' 8))
  $bar.Controls.Add((Nav-Button 'ic_gear' 'settings' 120))
  $bar.Controls.Add((Nav-Button 'ic_info' 'guide' 232))
  $form.Controls.Add($bar)
  $bar.BringToFront()

  $form.ResumeLayout($true)

}



$script:Page = 'games'

$script:Form = New-Object System.Windows.Forms.Form

$script:Form.Text = 'WolfCore Engine'

$script:Form.Size = New-Object System.Drawing.Size(1100, 700)

$script:Form.MinimumSize = New-Object System.Drawing.Size(900, 560)

$script:Form.StartPosition = 'CenterScreen'

$script:Form.Font = Font 10 $false

$iconPng = Join-Path $script:Here 'icon.png'

if (Test-Path $iconPng) { try { $bmp = New-Object System.Drawing.Bitmap($iconPng); $script:Form.Icon = [System.Drawing.Icon]::FromHandle($bmp.GetHicon()) } catch { } }



$script:Timer = New-Object System.Windows.Forms.Timer

$script:Timer.Interval = 1000

$script:Timer.Add_Tick({

  if ($script:Proc -and $script:Proc.HasExited) {

    $code = $script:Proc.ExitCode

    $script:Proc = $null
    Bridge-Close
    $script:Timer.Stop()

    $script:StatusText = if ($code -eq 0) { 'Game closed.' } else { "The game stopped (code $code). Settings > Crash logs shows why." }

    $script:Form.WindowState = 'Normal'; $script:Form.Opacity = 1

    $script:Form.Activate()

    Rebuild

  }

})



Rebuild

[void]$script:Form.ShowDialog()

