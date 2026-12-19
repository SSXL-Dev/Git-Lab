# WolfCore Engine launcher for Windows (Windows PowerShell + WinForms, nothing to install).
# Same pages as the Android app and the Linux launcher: Games, Settings, Guide.
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$script:Here = $PSScriptRoot
$script:Root = if ($env:WOLFCORE_DIR) { $env:WOLFCORE_DIR } else { Split-Path -Parent $PSScriptRoot }
$script:ConfDir = Join-Path $env:APPDATA 'wolfcore'
$script:ConfFile = Join-Path $script:ConfDir 'launcher.json'
$script:Log = Join-Path $script:ConfDir 'engine.log'
$script:Repo = 'https://github.com/SSXL-Dev/WolfCore-Engine'
$script:Version = ''
if (Test-Path (Join-Path $script:Here 'VERSION')) { $script:Version = (Get-Content (Join-Path $script:Here 'VERSION') -Raw).Trim() }

$script:Themes = @{
  'AMOLED' = @{ bg = '#000000'; card = '#0A0F14'; field = '#131A21'; line = '#1C252E'; text = '#F1F6FA'; sub = '#8A99A8'; on = '#1A1100' }
  'Dark'   = @{ bg = '#0E1419'; card = '#151C23'; field = '#1D2630'; line = '#2A3541'; text = '#E8EEF4'; sub = '#93A1AF'; on = '#1A1100' }
  'Light'  = @{ bg = '#F2F7FB'; card = '#FFFFFF'; field = '#E8F0F6'; line = '#D3E0EA'; text = '#0E1A24'; sub = '#5A6B7B'; on = '#FFFFFF' }
}
$script:Accents = @(
  @('Amber', '#F59E0B'), @('Sky Blue', '#38BDF8'), @('Lime Green', '#84CC16'),
  @('Violet', '#A78BFA'), @('Crimson', '#F43F5E'), @('Teal', '#14B8A6'))
$script:Games = @(
  @{ key = 'sp';   name = 'Single Player'; sub = 'RTCW campaign';          need = 'pak0.pk3';    color = '#4ADE80'; art = 'game_icon_sp.png' },
  @{ key = 'mp';   name = 'Multiplayer';   sub = 'RTCW online';            need = 'mp_pak0.pk3'; color = '#F87171'; art = 'game_icon_mp.png' },
  @{ key = 'coop'; name = 'Co-op';         sub = 'RTCW Coop · coopmain';   need = 'pak0.pk3';    color = '#60A5FA'; art = 'game_icon_coop.png' })
$script:MoveNames = @('Analog stick (floating)', 'Analog stick (fixed)', 'Square pad')
$script:LookNames = @('Drag anywhere', 'Square pad')
$script:Notice = 'This version uses a newer protocol than rtcwcoop 1.0.2 and the other official releases, so it cannot play with them. To play together across Android, Linux and Windows, everyone needs WolfCore Engine.'

# ---------------------------------------------------------------- settings file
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
$script:Conf = Load-Conf

function C($hex) { return [System.Drawing.ColorTranslator]::FromHtml($hex) }
function Theme-Name { $t = Get-Opt 'theme' 'AMOLED'; if ($script:Themes.ContainsKey($t)) { return $t } else { return 'AMOLED' } }
function Pal($k) { return C ($script:Themes[(Theme-Name)][$k]) }
function Accent-Hex { $i = [int](Get-Opt 'accent' 0); if ($i -lt 0 -or $i -ge $script:Accents.Count) { $i = 0 }; return $script:Accents[$i][1] }
function Font($size, $bold = $false) {
  $style = if ($bold) { [System.Drawing.FontStyle]::Bold } else { [System.Drawing.FontStyle]::Regular }
  return New-Object System.Drawing.Font('Segoe UI', [single]$size, $style)
}
function Has-File($folder, $name) { return (Test-Path (Join-Path (Join-Path $script:Root $folder) $name)) }

# ---------------------------------------------------------------- small builders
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
  $p.Add_Paint({ param($s, $e) $pen = New-Object System.Drawing.Pen($line); $e.Graphics.DrawRectangle($pen, 0, 0, $s.Width - 1, $s.Height - 1); $pen.Dispose() }.GetNewClosure())
  return $p
}
function New-Button($text, $kind = 'soft') {
  $b = New-Object System.Windows.Forms.Button
  $b.Text = $text; $b.FlatStyle = 'Flat'; $b.Cursor = 'Hand'; $b.AutoSize = $false
  $b.FlatAppearance.BorderSize = 1
  $b.Font = Font 10 $true
  if ($kind -eq 'play') {
    $b.BackColor = C (Accent-Hex); $b.ForeColor = Pal 'on'; $b.FlatAppearance.BorderSize = 0
    $b.Size = New-Object System.Drawing.Size(130, 40)
  } else {
    $b.BackColor = Pal 'field'; $b.ForeColor = Pal 'text'; $b.FlatAppearance.BorderColor = Pal 'line'
    $b.Size = New-Object System.Drawing.Size(130, 34)
  }
  return $b
}
function New-Section($text) {
  $l = New-Label $text.ToUpper() 9 $true 'sub'
  $l.Margin = New-Object System.Windows.Forms.Padding(2, 14, 0, 8)
  return $l
}
function New-Page {
  $f = New-Object System.Windows.Forms.FlowLayoutPanel
  $f.Dock = 'Fill'; $f.FlowDirection = 'TopDown'; $f.WrapContents = $false; $f.AutoScroll = $true
  $f.Padding = New-Object System.Windows.Forms.Padding(28, 24, 28, 24)
  $f.BackColor = Pal 'bg'
  $f.Add_Resize({ param($s, $e)
    $w = [Math]::Min(1100, $s.ClientSize.Width - 70)
    foreach ($c in $s.Controls) { if ($c -is [System.Windows.Forms.Panel] -or $c -is [System.Windows.Forms.TableLayoutPanel]) { $c.Width = [Math]::Max(300, $w) } }
  })
  return $f
}
function Page-Title($flow, $title, $sub) {
  $flow.Controls.Add((New-Label $title 22 $true 'text'))
  $s = New-Label $sub 10 $false 'sub'
  $s.Margin = New-Object System.Windows.Forms.Padding(2, 0, 0, 12)
  $flow.Controls.Add($s)
}
function Row-Label($card, $title, $sub, $y) {
  $card.Controls.Add((New-Label $title 11 $true 'text' 18 $y))
  if ($sub) { $card.Controls.Add((New-Label $sub 9 $false 'sub' 18 ($y + 24))) }
}
function Right-Anchor($c, $card, $y) {
  $c.Anchor = 'Top, Right'
  $c.Location = New-Object System.Drawing.Point(($card.Width - $c.Width - 18), $y)
}

# ---------------------------------------------------------------- pages
function Games-Page {
  $f = New-Page
  Page-Title $f 'Games' 'Pick a game and press Play'

  $card = New-Card 92
  Row-Label $card 'Game files folder' $null 14
  $path = New-Label (Join-Path $script:Root 'main') 9 $false 'sub' 18 40
  $card.Controls.Add($path)
  $card.Controls.Add((New-Label 'Copy your own RTCW files (pak0.pk3 ...) into the main folder. They are not included.' 9 $false 'sub' 18 62))
  $btn = New-Button 'Open folder'
  Right-Anchor $btn $card 14
  $btn.Add_Click({ $m = Join-Path $script:Root 'main'; New-Item -ItemType Directory -Force -Path $m | Out-Null; Start-Process explorer.exe $m })
  $card.Controls.Add($btn)
  $f.Controls.Add($card)

  $note = New-Card 84
  $note.Controls.Add((New-Label 'Network protocol' 10 $true 'accent' 18 10))
  $nt = New-Label $script:Notice 9 $false 'sub' 18 34
  $nt.AutoSize = $false; $nt.Size = New-Object System.Drawing.Size(900, 44); $nt.Anchor = 'Top, Left, Right'
  $note.Controls.Add($nt)
  $f.Controls.Add($note)

  $f.Controls.Add((New-Section 'Games'))
  $table = New-Object System.Windows.Forms.TableLayoutPanel
  $table.ColumnCount = 3; $table.RowCount = 1; $table.Height = 350; $table.Width = 600
  $table.BackColor = Pal 'bg'
  1..3 | ForEach-Object { [void]$table.ColumnStyles.Add((New-Object System.Windows.Forms.ColumnStyle([System.Windows.Forms.SizeType]::Percent, 33.33))) }
  $i = 0
  foreach ($g in $script:Games) {
    $ok = Has-File 'main' $g.need
    $c = New-Object System.Windows.Forms.Panel
    $c.Dock = 'Fill'; $c.BackColor = Pal 'card'
    $c.Margin = New-Object System.Windows.Forms.Padding(0, 0, 14, 0)
    $line = Pal 'line'
    $c.Add_Paint({ param($s, $e) $pen = New-Object System.Drawing.Pen($line); $e.Graphics.DrawRectangle($pen, 0, 0, $s.Width - 1, $s.Height - 1); $pen.Dispose() }.GetNewClosure())
    $stripe = New-Object System.Windows.Forms.Panel
    $stripe.Dock = 'Top'; $stripe.Height = 4; $stripe.BackColor = C $g.color
    $c.Controls.Add($stripe)
    $pic = New-Object System.Windows.Forms.PictureBox
    $pic.Size = New-Object System.Drawing.Size(150, 150); $pic.SizeMode = 'Zoom'; $pic.Top = 22
    $art = Join-Path (Join-Path $script:Here 'art') $g.art
    if (Test-Path $art) { $pic.Image = [System.Drawing.Image]::FromFile($art) }
    $c.Controls.Add($pic)
    $n = New-Label $g.name 14 $true 'text'; $n.Top = 184; $c.Controls.Add($n)
    $s2 = New-Label $g.sub 9 $false 'sub'; $s2.Top = 214; $c.Controls.Add($s2)
    $st = New-Label $(if ($ok) { 'READY' } else { 'MISSING ' + $g.need.ToUpper() }) 9 $true $(if ($ok) { 'accent' } else { 'sub' }); $st.Top = 238
    if (-not $ok) { $st.ForeColor = C '#EF6A5E' }
    $c.Controls.Add($st)
    $play = New-Button 'Play' 'play'; $play.Top = 278; $play.Tag = $g.key
    $play.Add_Click({ param($s, $e) Start-Game $s.Tag })
    $c.Controls.Add($play)
    $c.Add_Resize({ param($s, $e) foreach ($x in $s.Controls) { if ($x -isnot [System.Windows.Forms.Panel]) { $x.Left = [int](($s.Width - $x.Width) / 2) } } })
    $table.Controls.Add($c, $i, 0)
    $i++
  }
  $f.Controls.Add($table)
  $script:StatusLabel = New-Label $script:StatusText 9 $false 'sub'
  $f.Controls.Add($script:StatusLabel)
  return $f
}

function Settings-Page {
  $f = New-Page
  Page-Title $f 'Settings' 'Display, controls, engine and the look of this launcher'

  # ---- display
  $f.Controls.Add((New-Section 'Display'))
  $card = New-Card 128
  Row-Label $card 'Fullscreen (desktop size)' $null 16
  $cb = New-Object System.Windows.Forms.CheckBox; $cb.AutoSize = $true; $cb.Checked = [bool](Get-Opt 'fullscreen' $true)
  $cb.BackColor = [System.Drawing.Color]::Transparent
  Right-Anchor $cb $card 18
  $cb.Add_CheckedChanged({ param($s, $e) Set-Opt 'fullscreen' $s.Checked })
  $card.Controls.Add($cb)
  Row-Label $card 'Window size' 'Used when fullscreen is off, for example 1280x720.' 62
  $tb = New-Object System.Windows.Forms.TextBox; $tb.Width = 110; $tb.Text = [string](Get-Opt 'size' '1280x720')
  $tb.BackColor = Pal 'field'; $tb.ForeColor = Pal 'text'; $tb.BorderStyle = 'FixedSingle'
  Right-Anchor $tb $card 64
  $tb.Add_TextChanged({ param($s, $e) Set-Opt 'size' $s.Text })
  $card.Controls.Add($tb)
  $f.Controls.Add($card)

  # ---- touch controls (the same options as the Android app, off by default on a PC)
  $f.Controls.Add((New-Section 'Touch controls'))
  $card = New-Card 330
  Row-Label $card 'On-screen touch controls' 'For touchscreens. Off by default; the choices below are saved with your settings.' 16
  $master = New-Object System.Windows.Forms.CheckBox; $master.AutoSize = $true; $master.Checked = [bool](Get-Opt 'touch' $false)
  $master.BackColor = [System.Drawing.Color]::Transparent
  Right-Anchor $master $card 18
  $card.Controls.Add($master)
  $opts = New-Object System.Windows.Forms.Panel
  $opts.Location = New-Object System.Drawing.Point(0, 64); $opts.Size = New-Object System.Drawing.Size(1000, 256)
  $opts.BackColor = [System.Drawing.Color]::Transparent
  $card.Controls.Add($opts)
  $opts.Controls.Add((New-Label 'Button opacity' 11 $true 'text' 18 10))
  $tr = New-Object System.Windows.Forms.TrackBar; $tr.Minimum = 15; $tr.Maximum = 100; $tr.TickFrequency = 10; $tr.Width = 220
  $tr.Value = [Math]::Min(100, [Math]::Max(15, [int](Get-Opt 'opacity' 85))); $tr.Location = New-Object System.Drawing.Point(220, 4)
  $tr.Add_ValueChanged({ param($s, $e) Set-Opt 'opacity' $s.Value })
  $opts.Controls.Add($tr)
  $opts.Controls.Add((New-Label 'Vibration' 11 $true 'text' 18 56))
  $vb = New-Object System.Windows.Forms.CheckBox; $vb.AutoSize = $true; $vb.Checked = [bool](Get-Opt 'vibration' $true); $vb.Location = New-Object System.Drawing.Point(220, 58)
  $vb.BackColor = [System.Drawing.Color]::Transparent
  $vb.Add_CheckedChanged({ param($s, $e) Set-Opt 'vibration' $s.Checked })
  $opts.Controls.Add($vb)
  $y = 96
  foreach ($grp in @(@('move', 'Move control', $script:MoveNames), @('look', 'Look control', $script:LookNames))) {
    $opts.Controls.Add((New-Label $grp[1] 11 $true 'text' 18 $y))
    $x = 18
    for ($i = 0; $i -lt $grp[2].Count; $i++) {
      $b = New-Button $grp[2][$i]; $b.Width = 190; $b.Location = New-Object System.Drawing.Point($x, ($y + 28))
      if ($i -eq [int](Get-Opt $grp[0] 0)) { $b.FlatAppearance.BorderColor = C (Accent-Hex); $b.ForeColor = C (Accent-Hex) }
      $b.Tag = @($grp[0], $i)
      $b.Add_Click({ param($s, $e) Set-Opt $s.Tag[0] $s.Tag[1]; Rebuild })
      $opts.Controls.Add($b); $x += 200
    }
    $y += 76
  }
  $opts.Controls.Add((New-Label 'Invert look (Y axis)' 11 $true 'text' 18 ($y - 2)))
  $inv = New-Object System.Windows.Forms.CheckBox; $inv.AutoSize = $true; $inv.Checked = [bool](Get-Opt 'invert' $false); $inv.Location = New-Object System.Drawing.Point(220, ($y)); $inv.BackColor = [System.Drawing.Color]::Transparent
  $inv.Add_CheckedChanged({ param($s, $e) Set-Opt 'invert' $s.Checked })
  $opts.Controls.Add($inv)
  $opts.Enabled = $master.Checked
  $master.Tag = $opts
  $master.Add_CheckedChanged({ param($s, $e) Set-Opt 'touch' $s.Checked; $s.Tag.Enabled = $s.Checked })
  $f.Controls.Add($card)

  # ---- engine
  $f.Controls.Add((New-Section 'Engine'))
  $card = New-Card 92
  Row-Label $card 'Startup commands' 'Extra engine arguments, added to every game you start.' 14
  $ab = New-Object System.Windows.Forms.TextBox; $ab.Width = 360; $ab.Text = [string](Get-Opt 'args' '')
  $ab.BackColor = Pal 'field'; $ab.ForeColor = Pal 'text'; $ab.BorderStyle = 'FixedSingle'
  Right-Anchor $ab $card 30
  $ab.Add_TextChanged({ param($s, $e) Set-Opt 'args' $s.Text })
  $card.Controls.Add($ab)
  $f.Controls.Add($card)

  # ---- appearance
  $f.Controls.Add((New-Section 'Appearance'))
  $card = New-Card 190
  $card.Controls.Add((New-Label 'Mode' 11 $true 'text' 18 14))
  $x = 18
  foreach ($t in @('AMOLED', 'Dark', 'Light')) {
    $b = New-Button $t; $b.Width = 110; $b.Location = New-Object System.Drawing.Point($x, 44); $b.Tag = $t
    if ($t -eq (Theme-Name)) { $b.FlatAppearance.BorderColor = C (Accent-Hex); $b.ForeColor = C (Accent-Hex) }
    $b.Add_Click({ param($s, $e) Set-Opt 'theme' $s.Tag; Rebuild })
    $card.Controls.Add($b); $x += 120
  }
  $card.Controls.Add((New-Label 'Accent colour' 11 $true 'text' 18 96))
  $x = 18
  for ($i = 0; $i -lt $script:Accents.Count; $i++) {
    $b = New-Object System.Windows.Forms.Button
    $b.FlatStyle = 'Flat'; $b.Size = New-Object System.Drawing.Size(44, 44); $b.Location = New-Object System.Drawing.Point($x, 126)
    $b.BackColor = C $script:Accents[$i][1]; $b.Tag = $i; $b.Cursor = 'Hand'
    $b.FlatAppearance.BorderSize = if ($i -eq [int](Get-Opt 'accent' 0)) { 3 } else { 0 }
    $b.FlatAppearance.BorderColor = Pal 'text'
    $b.Add_Click({ param($s, $e) Set-Opt 'accent' $s.Tag; Rebuild })
    $card.Controls.Add($b); $x += 54
  }
  $f.Controls.Add($card)

  # ---- system
  $f.Controls.Add((New-Section 'System'))
  $card = New-Card 76
  Row-Label $card 'Start menu' 'Adds WolfCore Engine to your Start menu.' 14
  $b = New-Button 'Add shortcut'; Right-Anchor $b $card 20
  $b.Add_Click({ Add-Shortcut })
  $card.Controls.Add($b)
  $f.Controls.Add($card)

  # ---- about
  $f.Controls.Add((New-Section 'About'))
  $card = New-Card 76
  Row-Label $card ('WolfCore Engine ' + $script:Version) 'Developed by SSXL-Dev' 14
  $b2 = New-Button 'Open log'; Right-Anchor $b2 $card 20; $b2.Left -= 140
  $b2.Add_Click({ New-Item -ItemType Directory -Force -Path $script:ConfDir | Out-Null; Start-Process explorer.exe $script:ConfDir })
  $card.Controls.Add($b2)
  $b1 = New-Button 'Project page'; Right-Anchor $b1 $card 20
  $b1.Add_Click({ Start-Process $script:Repo })
  $card.Controls.Add($b1)
  $f.Controls.Add($card)
  return $f
}

function Guide-Page {
  $f = New-Page
  Page-Title $f 'Guide' 'How to get the game and start playing'
  $main = Join-Path $script:Root 'main'
  $steps = @(
    @('Get the game', 'WolfCore Engine does not contain any game data. You need your own copy of Return to Castle Wolfenstein, from Steam or GOG.'),
    @('Find the Main folder', 'Install it on a PC and open its install folder. The files you need are in its Main folder.'),
    @('Copy the .pk3 files', "Copy them into the main folder next to this launcher:`n$main`npak0.pk3 and sp_pak1 to sp_pak4 (single player), mp_pak0 to mp_pak5 (multiplayer)."),
    @('Check the cards', 'In Games, a card says READY when its files are found. If a file is missing, the card names it.'),
    @('Co-op', 'Co-op uses the RTCW 1.41 files. Its own data is included and is put in the coopmain folder when needed.'),
    @('Playing together', $script:Notice))
  $n = 1
  foreach ($s in $steps) {
    $card = New-Card 92
    $num = New-Label ([string]$n) 11 $true 'accent' 0 0
    $num.AutoSize = $false; $num.Size = New-Object System.Drawing.Size(36, 36); $num.TextAlign = 'MiddleCenter'
    $num.Location = New-Object System.Drawing.Point(18, 18); $num.BackColor = Pal 'field'
    $card.Controls.Add($num)
    $card.Controls.Add((New-Label $s[0] 11 $true 'text' 70 12))
    $d = New-Label $s[1] 9 $false 'sub' 70 38
    $d.AutoSize = $false; $d.Size = New-Object System.Drawing.Size(860, 48); $d.Anchor = 'Top, Left, Right'
    $card.Controls.Add($d)
    $f.Controls.Add($card)
    $n++
  }
  return $f
}

# ---------------------------------------------------------------- actions
$script:StatusText = ''
$script:Proc = $null

function Start-Game($key) {
  if ($script:Proc -and -not $script:Proc.HasExited) { [void][System.Windows.Forms.MessageBox]::Show('A game is already running.', 'WolfCore Engine'); return }
  $g = $script:Games | Where-Object { $_.key -eq $key }
  if (-not (Has-File 'main' $g.need)) {
    [void][System.Windows.Forms.MessageBox]::Show("$($g.need) is missing.`nCopy your own RTCW game files into:`n$(Join-Path $script:Root 'main')", 'WolfCore Engine')
    return
  }
  $args = @()
  if (Get-Opt 'fullscreen' $true) { $args += '+set r_fullscreen 1 +set r_mode -2' }
  else {
    $parts = ([string](Get-Opt 'size' '1280x720')).ToLower().Split('x')
    if ($parts.Count -ne 2 -or $parts[0].Trim() -notmatch '^\d+$' -or $parts[1].Trim() -notmatch '^\d+$') { $parts = @('1280', '720') }
    $args += "+set r_fullscreen 0 +set r_mode -1 +set r_customwidth $($parts[0].Trim()) +set r_customheight $($parts[1].Trim())"
  }
  $extra = [string](Get-Opt 'args' '')
  if ($extra) { $args += $extra }
  New-Item -ItemType Directory -Force -Path $script:ConfDir | Out-Null
  $bat = Join-Path $script:Root 'wolfcore.bat'
  $cmd = "/c `"`"$bat`" $key $($args -join ' ') > `"$script:Log`" 2>&1`""
  $script:Proc = Start-Process -FilePath 'cmd.exe' -ArgumentList $cmd -WorkingDirectory $script:Root -WindowStyle Hidden -PassThru
  $script:StatusText = 'Running...'
  if ($script:StatusLabel) { $script:StatusLabel.Text = $script:StatusText }
  $script:Form.WindowState = 'Minimized'
  $script:Timer.Start()
}

function Add-Shortcut {
  try {
    $dir = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs'
    $sh = New-Object -ComObject WScript.Shell
    $lnk = $sh.CreateShortcut((Join-Path $dir 'WolfCore Engine.lnk'))
    $lnk.TargetPath = Join-Path $script:Root 'wolfcore.bat'
    $lnk.WorkingDirectory = $script:Root
    $lnk.WindowStyle = 7
    $lnk.Description = 'Return to Castle Wolfenstein: single player, multiplayer and co-op'
    $lnk.Save()
    [void][System.Windows.Forms.MessageBox]::Show('Done. Look for WolfCore Engine in your Start menu.', 'WolfCore Engine')
  } catch {
    [void][System.Windows.Forms.MessageBox]::Show("Could not add the shortcut: $_", 'WolfCore Engine')
  }
}

# ---------------------------------------------------------------- window
function Nav-Button($text, $page, $y) {
  $b = New-Object System.Windows.Forms.Button
  $b.Text = '   ' + $text; $b.TextAlign = 'MiddleLeft'; $b.FlatStyle = 'Flat'; $b.Cursor = 'Hand'
  $b.FlatAppearance.BorderSize = 0; $b.Font = Font 11 $true
  $b.Size = New-Object System.Drawing.Size(194, 46); $b.Location = New-Object System.Drawing.Point(18, $y)
  $b.Tag = $page
  $active = ($page -eq $script:Page)
  $b.BackColor = if ($active) { C (Accent-Hex) } else { Pal 'card' }
  $b.ForeColor = if ($active) { Pal 'on' } else { Pal 'sub' }
  $b.Add_Click({ param($s, $e) $script:Page = $s.Tag; Rebuild })
  return $b
}

function Rebuild {
  $form = $script:Form
  $form.SuspendLayout()
  foreach ($c in @($form.Controls)) { $form.Controls.Remove($c); $c.Dispose() }
  $form.BackColor = Pal 'bg'

  $content = switch ($script:Page) { 'settings' { Settings-Page } 'guide' { Guide-Page } default { Games-Page } }
  $form.Controls.Add($content)

  $side = New-Object System.Windows.Forms.Panel
  $side.Dock = 'Left'; $side.Width = 230; $side.BackColor = Pal 'card'
  $icon = Join-Path $script:Here 'icon.png'
  if (Test-Path $icon) {
    $pb = New-Object System.Windows.Forms.PictureBox
    $pb.Size = New-Object System.Drawing.Size(84, 84); $pb.SizeMode = 'Zoom'; $pb.Location = New-Object System.Drawing.Point(73, 22)
    $pb.Image = [System.Drawing.Image]::FromFile($icon)
    $side.Controls.Add($pb)
  }
  foreach ($t in @(@('WolfCore Engine', 13, $true, 'text', 116), @('Return to Castle Wolfenstein', 8, $false, 'sub', 144))) {
    $l = New-Label $t[0] $t[1] $t[2] $t[3]; $l.AutoSize = $false; $l.Size = New-Object System.Drawing.Size(230, 24); $l.TextAlign = 'MiddleCenter'; $l.Location = New-Object System.Drawing.Point(0, $t[4])
    $side.Controls.Add($l)
  }
  $side.Controls.Add((Nav-Button 'Games' 'games' 190))
  $side.Controls.Add((Nav-Button 'Settings' 'settings' 244))
  $side.Controls.Add((Nav-Button 'Guide' 'guide' 298))
  $foot = New-Label ("SSXL-Dev · v" + $script:Version) 8 $false 'sub'
  $foot.AutoSize = $false; $foot.Size = New-Object System.Drawing.Size(230, 22); $foot.TextAlign = 'MiddleCenter'
  $foot.Anchor = 'Bottom, Left'; $foot.Location = New-Object System.Drawing.Point(0, ($side.Height - 40))
  $side.Controls.Add($foot)
  $form.Controls.Add($side)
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
    $script:Timer.Stop()
    $script:StatusText = if ($code -eq 0) { 'Game closed.' } else { "The game stopped (code $code). Settings > Open log shows why." }
    $script:Form.WindowState = 'Normal'
    $script:Form.Activate()
    Rebuild
  }
})

Rebuild
[void]$script:Form.ShowDialog()
