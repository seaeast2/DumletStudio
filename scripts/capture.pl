# Lossless APNG preview from actual RGB565 software frames.
use strict;
use warnings;
use Compress::Zlib;
binmode STDOUT;
sub chunk {
    my ($t,$v)=@_;
    print pack("N",length $v),$t,$v,pack("N",crc32($t.$v));
}
my ($id)=@ARGV;
die "expected dawn or flight" unless $id eq 'dawn' or $id eq 'flight';
my $step=$id eq 'dawn' ? 4 : 3;
my $length=$id eq 'dawn' ? 640 : 360;
my $base="build/cloud/offline-$id";
print "\x89PNG\r\n\x1a\n";
chunk("IHDR",pack("NNCCCCC",320,240,8,2,0,0,0));
chunk("acTL",pack("NN",$length/$step,0));
my $seq=0;
for(my $i=0; $i<$length; $i+=$step) {
    system("$base/player",$i+1,"anim.ppm")==0 or die "player failed";
    open my $f, '<:raw', "$base/anim.ppm" or die $!;
    die "bad header" unless <$f> eq "P6\n" && <$f> eq "320 240\n" && <$f> eq "255\n";
    my $raw='';
    for (1..240) {read($f,my $row,960)==960 or die; $raw.="\0".$row}
    close $f;
    chunk("fcTL",pack("NNNNNnnCC",$seq++,320,240,0,0,$step,30,0,0));
    if (!$i) {chunk("IDAT",compress($raw))}
    else {chunk("fdAT",pack("N",$seq++).compress($raw))}
}
chunk("IEND","");
