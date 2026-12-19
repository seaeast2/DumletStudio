use strict;
use warnings;
use Compress::Zlib;
binmode STDOUT;
sub chunk {my ($t,$v)=@_;print pack("N",length $v),$t,$v,pack("N",crc32($t.$v));}
die "bad frame" unless <STDIN> eq "P6\n" && <STDIN> eq "320 240\n" && <STDIN> eq "255\n";
my $raw='';
for(1..240){read(STDIN,my $row,960)==960 or die "short frame"; $raw.="\0".$row;}
print "\x89PNG\r\n\x1a\n";
chunk("IHDR",pack("NNCCCCC",320,240,8,2,0,0,0));
chunk("IDAT",compress($raw));
chunk("IEND","");
