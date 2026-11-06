# 复现与证据边界

以下 Python 是本轮执行脚本的记录；提取代码块到 worktree 的 ignored `build/skin-audit.py` 后运行。所有源码输入只读，输出限定该 worktree 的 docs/skin-26.60 与 build/skin-audit；没有执行 DLL、没有游戏入口。路径固定为本轮机器，不保证其他机器照抄可运行。

```powershell
python build/skin-audit.py inventory
python build/skin-audit.py sources
python build/skin-audit.py probes
```

probe-results.json 含最终 compiler/prelink/link/symbol_missing 完整 argv/退出码；SDK/LL 源码均留完整源文件哈希。原始 linker 输出按本机编码 GB18030 转 UTF-8，ASCII 装饰名原样保留。

`symbol_missing.lua` 的输入策略用于本轮：每个 TU 的 object、对应新生成的 prelink 库和项目包 libs，以及系统/包 libdir；工具不加载 DLL。脚本未触发主项目 target，也未更改共享包缓存。

```python
from pathlib import Path
import concurrent.futures, hashlib, json, os, re, subprocess, urllib.request

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'docs/skin-26.60'
TMP = ROOT / 'build/skin-audit'
OUT.mkdir(parents=True, exist_ok=True)
TMP.mkdir(parents=True, exist_ok=True)
SDK = Path(os.environ['LOCALAPPDATA']) / '.xmake/packages/l/levilamina/26.60.3/e3a0a9d742d44b83830e98abef0229d6'
PORT = Path(os.environ['LOCALAPPDATA']) / 'Temp/opencode/port-2660'
ART = Path(os.environ['LOCALAPPDATA']) / 'Temp/opencode/port-2660-artifacts/evidence/26.60.3-cursor-fix'

def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(text.replace('\r\n', '\n').replace('\n', '\r\n').encode('utf-8'))

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def inventory():
    names = {'SerializedSkinRef','SerializedSkinImpl','PersonaAppearance','GeometryInfo','GeometryPtr','GeometryGroup','Geometry','Image','TextureGroup','ActorRenderData','LocalPlayer','ClientSkinSystem','SkinInfoData','ArmSize','ArmSizeType','SkinProcessingRequest','PersonaNetworkHandlerDelegate','FrameUpdateContext','FrameUpdateContextBase','ClientSkinInfoData','ClientSkin','ThreadOwner','SkinImage','TexturePtr','BedrockTexture','BedrockTextureData','ClientTexture','ResourcePointer','ResourceBlockTemplate','AnimationComponent','ClientAnimationComponent','Skin','SkinRepository','IPersonaNetworkHandlerDelegate','RenderParams','ClientResourcePointer'}
    paths = sorted(p for p in (SDK/'include/mc').rglob('*.h') if p.stem in names)
    rows = []
    text = '# 26.60.3 实际 client SDK 证据摘录\n\n只读来源：`'+str(SDK)+'`。行号为实际安装文件行号；哈希为完整原文件 SHA256。\n'
    for p in paths:
        rel = p.relative_to(SDK/'include').as_posix()
        lines = p.read_text(encoding='utf-8').splitlines()
        rows.append({'path':rel,'sha256':sha(p),'lines':len(lines)})
        selected = list(enumerate(lines,1)) if len(lines)<250 else [(i,l) for i,l in enumerate(lines,1) if re.search(r'TypedStorage|MCAPI|MCNAPI|virtual .*skin|virtual .*Skin|GeometryPtr|mGeometry',l)]
        text += '\n## '+rel+'\n\nSHA256: `'+sha(p)+'`\n\n```cpp\n'+'\n'.join(f'{i}: {l}'.rstrip() for i,l in selected)+'\n```\n'
    for rel in ['world/actor/player/Player.h','client/game/IClientInstance.h','client/game/ClientInstance.h','client/network/LegacyClientNetworkHandler.h']:
        p=SDK/'include/mc'/rel
        lines=p.read_text(encoding='utf-8').splitlines()
        selected=[(i,l) for i,l in enumerate(lines,1) if re.search(r'mSkin|Skin|skin|mPersonaNetworkHandlerDelegate|mAnimationComponent',l)]
        text += '\n## mc/'+rel+'\n\nSHA256: `'+sha(p)+'`\n\n```cpp\n'+'\n'.join(f'{i}: {l}'.rstrip() for i,l in selected)+'\n```\n'
        rows.append({'path':'mc/'+rel,'sha256':sha(p),'lines':len(lines)})
    write(OUT/'sdk-excerpts.md',text)
    write(OUT/'sdk-inventory.json',json.dumps(rows,ensure_ascii=False,indent=2)+'\n')
    provenance={'sdk':str(SDK),'sdk_manifest_sha256':sha(SDK/'manifest.txt'),'actual_project_cache':str(PORT/'.xmake/windows/x64/cache/package'),'actual_cache_sha256':sha(PORT/'.xmake/windows/x64/cache/package'),'actual_build_log':str(ART/'build-client.txt'),'actual_build_log_sha256':sha(ART/'build-client.txt'),'main_tree_stale_cache':'26.51.9; compile_commands.json=26.51.7; not used','baseline':'3460455e9838049e8b970a145f02dd6db522a1f4'}
    write(OUT/'provenance.json',json.dumps(provenance,ensure_ascii=False,indent=2)+'\n')
    log=re.sub(r'\x1b\[[0-9;]*m','',(ART/'build-client.txt').read_text(encoding='utf-8'))
    write(OUT/'package-proof.txt','\n'.join(l for l in log.splitlines() if ('clang-cl -c' in l and 'SkinTextureSource.cpp' in l) or ('[Prelink]: Processing archive:' in l and 'levilamina' in l) or ('link.exe" -dll' in l))+'\n')
    print('inventory:',len(rows),'headers',flush=True)

def sources():
    req=urllib.request.Request('https://api.github.com/repos/LiteLDev/LeviLamina/git/trees/v26.60.3?recursive=1',headers={'User-Agent':'TaCZ-readonly-skin-audit'})
    data=json.load(urllib.request.urlopen(req,timeout=40))
    tree=data['tree']
    names=['ThreadOwner.h','ClientSkinSystem.h','SkinProcessingRequest.h','PersonaNetworkHandlerDelegate.h','GeometryPtr.h','GeometryInfo.h','Geometry.h','GeometryGroup.h','FrameUpdateContext.h','FrameUpdateContextBase.h','SerializedSkinRef.h','SerializedSkinImpl.h','SkinInfoData.h','PersonaAppearance.h','Image.cpp','Skin.h','SkinRepository.h','TextureGroup.h','ActorRenderData.h','ClientTexture.h','ClientAnimationComponent.h','RenderParams.h']
    chosen=[x['path'] for x in tree if Path(x['path']).name in names and x['type']=='blob']
    write(OUT/'ll-source-tree.json',json.dumps({'tag':'v26.60.3','tree_sha':data['sha'],'truncated':data.get('truncated'),'selected_paths':chosen,'skin_cpp_files':[x['path'] for x in tree if x['path'].endswith('.cpp') and any(n in x['path'] for n in ['Skin','Persona','FrameUpdate','ThreadOwner'])]},ensure_ascii=False,indent=2)+'\n')
    def fetch(rel):
        url='https://raw.githubusercontent.com/LiteLDev/LeviLamina/v26.60.3/'+rel
        raw=urllib.request.urlopen(url,timeout=40).read()
        text=raw.decode('utf-8')
        return rel,url,raw,text
    results=[]
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        for result in pool.map(fetch,chosen): results.append(result)
    text='# LeviLamina v26.60.3 源码证据\n\n固定 tag，源码树 SHA：`'+data['sha']+'`；保留源路径用于 client/双端判定。声明不能证明调用顺序。源码树未截断；本次未发现皮肤/Persona/FrameUpdate/ThreadOwner 对应的原生 .cpp 实现。\n\n| 路径 | 完整原文 SHA256 | 内容类别 |\n| --- | --- | --- |\n'
    for rel,url,raw,body in results:
        category='LL 图像工具实现；不包含皮肤发布协议' if rel.endswith('Image.cpp') else ('server 空类/占位声明' if rel.startswith('src-server/') else ('模板字段，未声明读取/锁定/线程转移接口' if rel.endswith('ThreadOwner.h') else ('空基类声明，未解释其完整性' if rel.endswith('FrameUpdateContextBase.h') else '类型布局和函数声明，非原生实现')))
        text+='| `'+rel+'` | `'+hashlib.sha256(raw).hexdigest()+'` | '+category+' |\n'
    text+='\n读取方法：将表中路径接到 `https://raw.githubusercontent.com/LiteLDev/LeviLamina/v26.60.3/` 后；网络原文只读取得并计算哈希，不据声明补出原生实现。\n'
    write(OUT/'ll-source.md',text)
    print('source:',len(results),'files',flush=True)

def probes():
    includes='''#include "mc/client/components/ClientSkin.h"
#include "mc/client/components/ClientSkinSystem.h"
#include "mc/client/model/Geometry.h"
#include "mc/client/model/GeometryGroup.h"
#include "mc/client/model/GeometryInfo.h"
#include "mc/client/model/GeometryPtr.h"
#include "mc/client/network/PersonaNetworkHandlerDelegate.h"
#include "mc/client/network/SkinProcessingRequest.h"
#include "mc/client/persona/Skin.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/renderer/FrameUpdateContext.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/actor/ActorRenderData.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/world/actor/player/SerializedSkinImpl.h"
#include "mc/world/actor/player/AnimatedImageData.h"
#include "mc/world/actor/player/SerializedPersonaPieceHandle.h"
#include <type_traits>
#define PROBE extern "C" __declspec(dllexport)
'''
    bodies={
    'api':'''PROBE void frame(FrameUpdateContext& f, IClientInstance& c) { ClientSkinSystem::frameUpdate(f,c); }
PROBE void create(IClientInstance& c, AnimationComponent& a, SerializedSkinRef const& s) { ClientSkinSystem::createOrUpdate(c,a,s,nullptr,nullptr,false,{}); }
PROBE void apply(IClientInstance& c, Player& p, SerializedSkinRef const& s) { ClientSkinSystem::applySkinToPlayer(c,p,s); }
PROBE bool ready(IClientInstance& c, std::string_view n) { return ClientSkinSystem::isAnySkinOfNameInitialized(c,n); }
PROBE void lifecycle(IClientInstance& c, std::string const& n) { ClientSkinSystem::tick(c); ClientSkinSystem::reload(c); ClientSkinSystem::remove(c,n); ClientSkinSystem::shutdown(c); }
PROBE void update(ClientSkinInfoData& i, SerializedSkinRef const& s) { i.$updateSkin(s,nullptr,nullptr); }
PROBE bool valid(ClientSkinInfoData& i) { return i.$hasValidTexture(); }
PROBE bool ref_valid(SerializedSkinRef const& s) { return s.isValid(); }
PROBE void clone_ref(SerializedSkinRef& a, SerializedSkinRef const& b) { a=b; }
PROBE void release_ref(SerializedSkinRef* s) { s->~SerializedSkinRef(); }
PROBE bool image_empty(mce::Image const& i) { return i.isEmpty(); }
PROBE mce::ClientTexture handle_copy(mce::ClientTexture const& h) { return h; }
PROBE mce::TexturePtr texture(BedrockTexture const& b, ResourceLocation const& r, cg::TextureSetLayerType l) { return mce::TexturePtr(b,r,l); }
PROBE void release_texture(mce::TexturePtr* p) { p->~TexturePtr(); }
PROBE BedrockTexture& upload(mce::TextureGroup& g, ResourceLocation const& r, cg::ImageBuffer b) { return g.uploadTexture(r,std::move(b)); }
''',
    'virtual':'''PROBE LocalPlayer* local(IClientInstance& c) { return c.getLocalPlayer(); }
PROBE auto subclient(IClientInstance& c) { return c.getClientSubId(); }
PROBE auto textures(IClientInstance& c) { return c.getTextureGroup(); }
PROBE auto geometries(IClientInstance& c) { return c.getGeometryGroup(); }
PROBE PersonaAppearance const* remote(IPersonaNetworkHandlerDelegate const& d, mce::UUID const& id) { return d.tryGetRemoteAppearance(id); }
''',
    'fields':'''static_assert(sizeof(ClientSkin)==384);
static_assert(sizeof(ClientSkinInfoData)==328);
static_assert(sizeof(mce::Image)==48);
static_assert(sizeof(mce::ClientTexture)==16);
static_assert(!std::is_empty_v<GeometryPtr> && !std::is_empty_v<GeometryInfo>);
static_assert(std::is_empty_v<FrameUpdateContextBase>);
PROBE auto skin_owner(Player const& p) { return p.mSkin.get()->mSkinImpl.get(); }
PROBE int guarded_fields(SerializedSkinImpl const& s) { return int(s.mArmSizeType) + int(s.mIsPersona) + int(s.mPersonaPieces->size()) + int(s.mSkinAnimatedImages->size()) + int(s.mFullId->size()) + int(s.mDefaultGeometryName->size()); }
PROBE auto cpu_image(SerializedSkinImpl const& s) { return &s.mSkinImage.get().mImageBytes; }
PROBE auto texture_data(ClientSkin const& s) { return s.mSkinInfoData->mSkinTexture->mBedrockTextureData.get(); }
PROBE auto geometry_info(GeometryPtr const& p) { return p.mGeometryInfoPtr.get(); }
PROBE auto geometry(GeometryInfo const& i) { return i.mPtr.get(); }
PROBE auto actor(ActorRenderData const& d) { return d.mActor; }
PROBE auto request(SkinProcessingRequest const& r) { return r.mRequestId; }
PROBE auto appearance_arm(PersonaAppearance const& a) { return a.mCustomSkinArmSize; }
PROBE auto thread_marker(SerializedSkinRef const& s) { return s.mSkinImpl.get()->mThreadIdInitialized; }
''',
    'missing':'''PROBE void request_apply(PersonaNetworkHandlerDelegate& d,IClientInstance& c,SkinProcessingRequest const& r,SerializedSkinRef const& s) { d._applyPlayerSkin(c,r,s,nullptr,nullptr); }
PROBE void request_cancel(PersonaNetworkHandlerDelegate& d,mce::UUID const& id) { d._removeOldSkinProcessRequests(id); }
PROBE PersonaAppearance const* request_remote(PersonaNetworkHandlerDelegate const& d,mce::UUID const& id) { return d.$tryGetRemoteAppearance(id); }
PROBE Geometry::Node const* request_node(Geometry const& g,std::string_view n) { return g.getNode(n); }
PROBE mce::Image const* request_image(Skin const& s,Bedrock::NotNullNonOwnerPtr<MinecraftGraphics> const& g) { return s.getSkinImage(g); }
'''}
    text='# 类型化编译/链接探针（只作证据，不执行）\n\n从下列 C++ 代码块提取为独立 TU。各 TU 先加入公共包含；没有 hook、地址转换或运行入口。DLL 只链接，不加载。\n\n## common\n\n```cpp\n'+includes+'```\n'
    for name,body in bodies.items():
        text+='\n## '+name+'\n\n```cpp\n'+body+'```\n'
        write(TMP/(name+'.cpp'),includes+body)
    write(OUT/'probes.md',text)
    cache=(PORT/'.xmake/windows/x64/cache/toolchain').read_text(encoding='utf-8')
    env=os.environ.copy()
    env['VSLANG']='1033'
    for k in ['INCLUDE','LIB','LIBPATH']:
        env[k]=re.search(r'\b'+k+r' = \[\[(.*?)\]\]',cache,re.S).group(1)
    log=re.sub(r'\x1b\[[0-9;]*m','',(ART/'build-client.txt').read_text(encoding='utf-8'))
    line=next(l for l in log.splitlines() if 'clang-cl -c' in l and l.endswith('SkinTextureSource.cpp'))
    base=[a for a in line.split() if not a.startswith(('-Fo','-Fd','-I','-DTACZ_VERSION'))][:-1]
    base=[a for a in base if a not in ['-O2','-Zi','-FS']]+['-Od','-Wno-deprecated-declarations']
    compiler=base[0]
    linker=Path(r'E:\Programs\Microsoft Visual Studio\18\BuildTools\VC\Tools\MSVC\14.51.36231\bin\HostX64\x64\link.exe')
    prelink=Path(os.environ['LOCALAPPDATA'])/'.xmake/packages/p/prelink/v0.8.8/aa6988194f484f41a283d8f8c5dfea72/bin/prelink.exe'
    bedrock=Path(os.environ['LOCALAPPDATA'])/'.xmake/packages/b/bedrockdata/v26.60.5-client.9/eee80df32cc44c0f9692fed5872b3af4/bin/bedrock_runtime_data'
    deps=[SDK/'lib/LeviLamina.lib']
    package=(PORT/'.xmake/windows/x64/cache/package').read_text(encoding='utf-8')
    deps += [Path(p) for p in re.findall(r'\[\[([^\]\n]+\.lib)\]\]',package) if 'levilamina' not in p]
    deps=list(dict.fromkeys(deps))
    results=[]
    def run(name,argv):
        r=subprocess.run([str(a) for a in argv],cwd=ROOT,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        try: decoded=r.stdout.decode('utf-8')
        except UnicodeDecodeError: decoded=r.stdout.decode('gb18030',errors='replace')
        write(OUT/(name+'.txt'),decoded)
        if name=='link-missing': (TMP/'link-errors.raw').write_bytes(r.stdout)
        results.append({'step':name,'exit':r.returncode,'argv':[str(a) for a in argv]})
        print(name,r.returncode,flush=True)
        return r.returncode
    for name in bodies:
        obj=TMP/(name+'.obj')
        if run('compile-'+name,base+['-Fo'+str(obj),str(TMP/(name+'.cpp'))]): continue
        dest=TMP/name
        (dest/'lib').mkdir(parents=True,exist_ok=True)
        if run('prelink-'+name,[prelink,'client-windows-x64',dest,bedrock,obj,*deps]): continue
        libs=[dest/'lib/bedrock_runtime_api.lib',*deps]
        argv=[linker,'/dll','/nologo','/machine:x64','/opt:ref','/out:'+str(TMP/(name+'.dll')),obj,*libs,'ucrt.lib','vcruntime.lib','kernel32.lib']
        run('link-'+name,argv)
        if name=='missing': write(OUT/'link-errors.txt',(OUT/'link-missing.txt').read_text(encoding='utf-8'))
        tool=PORT/'symbol_missing.exe'
        if tool.is_file():
            rsp=TMP/(name+'.rsp')
            write(rsp,'\n'.join(str(p) for p in [obj,*libs])+'\n')
            run('symbol-missing-'+name,[tool,'--no-fail','--demangle','--report='+str(OUT/('symbol_missing-'+name)),'@'+str(rsp),*['--libdir='+p for p in env['LIB'].split(';')],*['--libdir='+str(p.parent) for p in deps]])
    write(OUT/'probe-results.json',json.dumps(results,ensure_ascii=False,indent=2)+'\n')

if __name__=='__main__':
    import sys
    for action in sys.argv[1:] or ['inventory','sources','probes']:
        globals()[action]()

```
