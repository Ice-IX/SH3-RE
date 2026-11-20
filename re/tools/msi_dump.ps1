param($msi, $sql)
$i = New-Object -ComObject WindowsInstaller.Installer
$db = $i.GetType().InvokeMember('OpenDatabase','InvokeMethod',$null,$i,@($msi,0))
$v = $db.GetType().InvokeMember('OpenView','InvokeMethod',$null,$db,@($sql))
[void]$v.GetType().InvokeMember('Execute','InvokeMethod',$null,$v,$null)
while ($true) {
  $r = $v.GetType().InvokeMember('Fetch','InvokeMethod',$null,$v,$null)
  if ($r -eq $null) { break }
  $n = $r.GetType().InvokeMember('FieldCount','GetProperty',$null,$r,$null)
  $cols = for ($k=1; $k -le $n; $k++) { $r.GetType().InvokeMember('StringData','GetProperty',$null,$r,@($k)) }
  $cols -join "`t"
}
