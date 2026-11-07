"""Generate small numeric fixtures by executing the read-only Java AdsCurve switch.
No Gson/Minecraft jar is needed: replace only Mth.clamp and the easeInExpo call.
The Java formulas themselves are extracted unchanged, not reimplemented in Python.
Usage: python scripts/ads-java-fixture.py --reference-root <_reference> --output <header>
"""
import argparse
from pathlib import Path
import subprocess
import tempfile
import os

p = argparse.ArgumentParser()
p.add_argument('--reference-root', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
source = (a.reference_root / 'TACZ-1.2.0/src/main/java/com/tacz/guns/client/resource/pojo/display/gun/AdsCurve.java').read_text(encoding='utf-8')
switch = source[source.index('return switch (ease)'):source.index('\n    private enum Ease')]
switch = switch[:switch.rindex('}')]
switch = switch.replace('Mth.clamp', 'clamp').replace('Easing.easeInExpo', 'expo')
names = ['LINEAR', 'SMOOTHSTEP'] + ['EASE_' + direction + '_' + family
    for family in ['SINE', 'QUAD', 'CUBIC', 'QUART', 'QUINT', 'EXPO', 'CIRC', 'BACK']
    for direction in ['IN', 'OUT', 'IN_OUT']]
java = '''import java.util.Locale;
class AdsFixture {
enum Ease { %s }
static float clamp(float x,int lo,int hi) { return Math.max(lo,Math.min(hi,x)); }
static double expo(double x) { return x<=0?0:x>=1?1:Math.pow(2,10*x-10); }
static float evaluate(Ease ease,float t) { %s }
public static void main(String[] args) {
Locale.setDefault(Locale.ROOT);
for (Ease e:Ease.values()) {
System.out.print("    {");
for (float t:new float[]{-.25f,0,.25f,.5f,.75f,1,1.25f}) System.out.printf("%%.9gf,",evaluate(e,t));
System.out.println("},");
}
}}
''' % (','.join(names), switch)
temp_root = Path(os.environ.get('LOCALAPPDATA', tempfile.gettempdir())) / 'Temp/opencode'
temp_root.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix='tacz-ads-java-', dir=temp_root) as tmp:
    path = Path(tmp) / 'AdsFixture.java'
    path.write_text(java, encoding='utf-8')
    result = subprocess.run(['java', str(path)], check=True, capture_output=True, text=True)
a.output.parent.mkdir(parents=True, exist_ok=True)
text = ('// Generated from Java TACZ 1.2.0 AdsCurve.java by scripts/ads-java-fixture.py\n'
    'inline constexpr float javaAdsValues[26][7] = {\n' + result.stdout + '};\n')
a.output.write_bytes(text.replace('\r\n', '\n').replace('\n', '\r\n').encode('utf-8'))
