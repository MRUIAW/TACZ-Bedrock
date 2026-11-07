"""Execute Java 1.2.0's actual mouse sensitivity block without Minecraft dependencies."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

p = argparse.ArgumentParser()
p.add_argument('--reference-root', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = a.reference_root / 'TACZ-1.2.0/src/main/java/com/tacz/guns'
mouse = (root / 'mixin/client/MouseHandlerMixin.java').read_text(encoding='utf-8')
block = mouse[mouse.index('float progress = IGunOperator'):mouse.index('// 最终结果')]
for old, new in {
    'IGunOperator.fromLivingEntity(player).getSynAimingProgress()': 'synced',
    'ZoomConfig.ZOOM_SENSITIVITY_BASE_MULTIPLIER.get()': 'extra',
    'minecraft.options.fov().get()': 'base',
    'ZoomConfig.SCREEN_DISTANCE_COEFFICIENT.get()': 'mdv',
}.items():
    assert old in block
    block = block.replace(old, new)
math = (root / 'util/math/MathUtil.java').read_text(encoding='utf-8')
methods = math[math.index('public static double magnificationToFov(double'):math.index('public static double copySign')]
easing = (root / 'util/math/Easing.java').read_text(encoding='utf-8')
easing = easing[easing.index('public class Easing'):].replace('public class Easing', 'class Easing', 1)
java = '''import java.util.Locale;
class MathUtil { %s }
%s
class SensitivityFixture {
static double evaluate(double base,float zoomLevel,float synced,double mdv,double extra) {
%s
return denominator;
}
public static void main(String[] args) {
Locale.setDefault(Locale.ROOT);
for (double base:new double[]{70,107.80f})
for (float zoom:new float[]{1.2f,1.33f})
for (double mdv:new double[]{1,1.33f})
for (double extra:new double[]{0,1,2})
for (int i=0;i<=10;i++) System.out.printf("    %%.17g,%%s",evaluate(base,zoom,i/10.f,mdv,extra),System.lineSeparator());
}}
''' % (methods, easing, block)
temp_root = Path(os.environ['LOCALAPPDATA']) / 'Temp/opencode'
with tempfile.TemporaryDirectory(prefix='tacz-sensitivity-java-', dir=temp_root) as tmp:
    path = Path(tmp) / 'SensitivityFixture.java'
    path.write_text(java, encoding='utf-8')
    subprocess.run(['javac', '-encoding', 'UTF-8', str(path)], check=True, capture_output=True)
    result = subprocess.run(['java', '-cp', tmp, 'SensitivityFixture'], check=True, capture_output=True, text=True)
text = ('// Generated from TACZ 1.2.0 MouseHandlerMixin, Easing and MathUtil.\n'
        '// scripts/ads-sensitivity-java-fixture.py; base/zoom/mdv/extra/p loop order.\n'
        'inline constexpr double javaSensitivityValues[] = {\n' + result.stdout + '};\n')
a.output.write_bytes(text.replace('\r\n', '\n').replace('\n', '\r\n').encode('utf-8'))
