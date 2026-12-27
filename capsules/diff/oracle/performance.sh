#!/bin/bash
# Compare all rendered reports, including wording. Time the kernel after
# warmup. Process RSS and writes include warmup and loading the corpus.
set -euo pipefail
cd "$(dirname "$0")/../../.."
export PATH="$JAVA_HOME/bin:$PATH"
ulimit -c 0
w=$(mktemp -d /dev/shm/wl-diff-compare.XXXXXXXX)
trap 'rm -rf -- "$w"' EXIT
cat > "$w/Test.java" <<'JAVA'
import java.nio.*;
import java.nio.file.*;
import static java.nio.charset.StandardCharsets.UTF_8;
import worldline.testkit.DomainTraceDiff;
import worldline.testmodel.EvidenceDomain;
public class Test {
 static String read(ByteBuffer b){byte[] v=new byte[b.getInt()];b.get(v);return new String(v,UTF_8);}
 public static void main(String[] argv) throws Exception {
   var b=ByteBuffer.wrap(Files.readAllBytes(Path.of("capsules/diff/cases.bin"))).order(ByteOrder.LITTLE_ENDIAN);
   System.out.println(read(b));
   String[][] cases = new String[3345][3];int n=0;
   while(b.hasRemaining()){
     String s=read(b);int cut=s.indexOf(0);
     cases[n++]=new String[]{cut<0?s:s.substring(0,cut),cut<0?"":s.substring(cut+1),read(b)};
   }
   if(n!=3345)throw new AssertionError(n);
   for(int r=0;r<35;r++){
     long start=System.nanoTime();
     for(var row:cases) {
       var report=DomainTraceDiff.compare(EvidenceDomain.SERVER_SIMULATION,"left",row[0],"right",row[1]).render();
       if(!report.equals(row[2]))throw new AssertionError(report);
     }
     long elapsed=System.nanoTime()-start;
     if(r>=20)System.out.printf("java %.3f%n",elapsed*1e-6);
   }
 }
}
JAVA
cat > "$w/t.c" <<'C'
#include "capsule.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <assert.h>
static str get(FILE*f){
  uint32_t len;
  assert(fread(&len,4,1,f)==1 && len<4000000);
  char *s=malloc(len+1); assert(s && fread(s,1,len,f)==len);s[len]=0;
  return (str){s,len};
}
static double ms(void) {struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec*1e-6;}
int main(void){
 FILE*f=fopen("capsules/diff/cases.bin","rb");assert(f);
 get(f);
 static str cases[3345][3];
 for(int i=0;i<3345;i++){
    str v=get(f);const char *c=memchr(v.p,0,v.n);
    cases[i][0]=c?(str){v.p,c-v.p}:v;
    cases[i][1]=c?(str){c+1,v.n-(c-v.p)-1}:S("");
    cases[i][2]=get(f);
 }
 assert(fgetc(f)==EOF);fclose(f);
 arena a=arena_new(1<<22);
 for(int r=0;r<35;r++){
    double t=ms();
    for(int i=0;i<3345;i++){
       a.used=0;bool match;
       str report=diff(&a,S("left"),cases[i][0],S("right"),cases[i][1],&match);
       assert(str_eq(report,cases[i][2]));
    }
    double elapsed=ms()-t;if(r>=20)printf("C %.3f\n",elapsed);
 }
}
C
sources=$(find "$WORLDLINE2/platform" "$WORLDLINE2/playtest" -path '*/src/main/java' -type d | paste -sd:)
javac -nowarn -proc:none -d "$w" -sourcepath "$sources" "$w/Test.java"
clang -O3 -Icapsules/diff "$w/t.c" capsules/diff/diff.c capsules/base/base.c -o "$w/t"
stat -c '%n %s bytes' "$w/t"
find "$w" -name '*.class' -printf '%s\n' | awk '{n+=$1}END{print n,"bytes of class files"}'
java -version; clang --version | head -1
for r in 1 2 3; do
  /usr/bin/time -f 'C wall_s=%e peak_KiB=%M fs_outputs=%O' "$w/t" > "$w/c.csv"
  /usr/bin/time -f 'Java wall_s=%e peak_KiB=%M fs_outputs=%O' java -Xms256m -Xmx512m -cp "$w" Test > "$w/j.csv"
  for col in c j; do grep -E '^(java|C) ' "$w/$col.csv" | sort -nk2 | awk 'NR==1 ||NR==8||NR==15{print}'; done
done
