param($msi, $src, $dst)
$i = New-Object -ComObject WindowsInstaller.Installer
$db = $i.GetType().InvokeMember('OpenDatabase','InvokeMethod',$null,$i,@($msi,0))
function Q($sql){ $v=$db.GetType().InvokeMember('OpenView','InvokeMethod',$null,$db,@($sql)); $v.GetType().InvokeMember('Execute','InvokeMethod',$null,$v,$null); $rows=@()
  while($r=$v.GetType().InvokeMember('Fetch','InvokeMethod',$null,$v,$null)){ $n=$r.GetType().InvokeMember('FieldCount','GetProperty',$null,$r,$null); $row=@(); for($k=1;$k -le $n;$k++){ $row+=$r.GetType().InvokeMember('StringData','GetProperty',$null,$r,@($k)) }; $rows+=,$row }; return ,$rows }
$dirs=@{}; foreach($d in (Q 'SELECT Directory, Directory_Parent, DefaultDir FROM Directory')){ $dirs[$d[0]]=$d }
function DirPath($id){ if(-not $dirs.ContainsKey($id)){return ''}; $d=$dirs[$id]; $name=($d[2] -split ':')[-1]; $name=($name -split '\|')[-1]; if($name -eq '.' -or $id -eq 'TARGETDIR' -or $d[1] -eq ''){ $name='' }; $p= if($d[1] -and $d[1] -ne $id){ DirPath $d[1] } else { '' }; if($name){ return (Join-Path $p $name) } else { return $p } }
$comps=@{}; foreach($c in (Q 'SELECT Component, Directory_ FROM Component')){ $comps[$c[0]]=$c[1] }
foreach($f in (Q 'SELECT File, FileName, Component_ FROM File')){
  $name=($f[1] -split '\|')[-1]; $rel=Join-Path (DirPath $comps[$f[2]]) $name
  $s=Join-Path $src $f[0]; if(Test-Path $s){ $t=Join-Path $dst $rel; New-Item -ItemType Directory -Force (Split-Path $t) | Out-Null; Copy-Item $s $t -Force; $rel } else { "MISSING $($f[0]) $rel" }
}
