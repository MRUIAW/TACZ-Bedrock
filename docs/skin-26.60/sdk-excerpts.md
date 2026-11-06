# 26.60.3 实际 client SDK 证据摘录

只读来源：`C:\Users\MRUIAW\AppData\Local\.xmake\packages\l\levilamina\26.60.3\e3a0a9d742d44b83830e98abef0229d6`。行号为实际安装文件行号；哈希为完整原文件 SHA256。

## mc/client/components/ClientSkin.h

SHA256: `600ea47a7dae710afb1c13f41660195e62a7a39cab0316847d3285144c00eed9`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/client/persona/ClientSkinInfoData.h"
7: #include "mc/deps/ecs/EntityId.h"
8: #include "mc/deps/game_refs/OwnerPtr.h"
9:
10: // auto generated forward declare list
11: // clang-format off
12: class GeometryGroup;
13: // clang-format on
14:
15: struct ClientSkin {
16: public:
17:     // member variables
18:     // NOLINTBEGIN
19:     ::ll::TypedStorage<1, 1, bool>                                mInitialized;
20:     ::ll::TypedStorage<1, 1, bool>                                mIsLoadingGeometry;
21:     ::ll::TypedStorage<4, 4, int>                                 mReferenceCount;
22:     ::ll::TypedStorage<8, 32, ::OwnerPtr<::EntityId>>             mEntity;
23:     ::ll::TypedStorage<8, 328, ::ClientSkinInfoData>              mSkinInfoData;
24:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::GeometryGroup>> mClientSkinGeometryGroup;
25:     // NOLINTEND
26: };
```

## mc/client/components/ClientSkinSystem.h

SHA256: `4c92360f234231e22db77c240e9532ec23677456949c16e4f477be944385f3c2`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/utility/NonOwnerPointer.h"
7:
8: // auto generated forward declare list
9: // clang-format off
10: class ActorResourceDefinition;
11: class ActorResourceDefinitionGroup;
12: class AnimationComponent;
13: class ClientLevel;
14: class ExpressionNode;
15: class FrameUpdateContext;
16: class HashedString;
17: class IClientInstance;
18: class Player;
19: class RenderControllerGroup;
20: class RenderControllerPtr;
21: class ResourceLoadManager;
22: class SerializedSkinRef;
23: class WeakEntityRef;
24: struct ClientSkin;
25: namespace mce { struct Image; }
26: // clang-format on
27:
28: class ClientSkinSystem {
29: public:
30:     // ClientSkinSystem inner types define
31:     using RenderControllerList = ::std::vector<::std::pair<::RenderControllerPtr, ::ExpressionNode>>;
32:
33: public:
34:     // static functions
35:     // NOLINTBEGIN
36:     MCAPI static void _setupPersonaLodRenderControllers(
37:         bool                                                          lodReady,
38:         ::std::shared_ptr<::ActorResourceDefinition> const&           resourceDef,
39:         ::Bedrock::NotNullNonOwnerPtr<::RenderControllerGroup> const& renderControllerGroup
40:     );
41:
42:     MCAPI static bool _setupPersonaLodTextureAndGeometry(
43:         ::ClientSkin const&                                                  skin,
44:         ::SerializedSkinRef const&                                           serializedSkin,
45:         ::std::shared_ptr<::ActorResourceDefinition> const&                  resourceDef,
46:         ::Bedrock::NotNullNonOwnerPtr<::ActorResourceDefinitionGroup> const& resourceDefinitions
47:     );
48:
49:     MCAPI static void _updateClientSkin(
50:         ::IClientInstance&                                   client,
51:         ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager> resourceLoadManager,
52:         ::ClientSkin&                                        clientSkin,
53:         ::SerializedSkinRef const&                           skin,
54:         ::mce::Image const*                                  image,
55:         ::mce::Image const*                                  capeImage,
56:         bool                                                 isAsync,
57:         ::std::function<void()>                              geoFinishedCallback
58:     );
59:
60:     MCAPI static void addPlayerToFireEvent(::HashedString identifier, ::Player const* player);
61:
62:     MCAPI static void applySkinToPlayer(::IClientInstance& client, ::Player& player, ::SerializedSkinRef const& skin);
63:
64:     MCAPI static void createOrUpdate(
65:         ::IClientInstance&         client,
66:         ::AnimationComponent&      animationComponent,
67:         ::SerializedSkinRef const& skin,
68:         ::mce::Image const*        image,
69:         ::mce::Image const*        capeImage,
70:         bool                       isAsync,
71:         ::std::function<void()>    geoFinishedCallback
72:     );
73:
74:     MCAPI static bool doesRenderControllerListHaveRenderer(
75:         ::std::vector<::std::pair<::RenderControllerPtr, ::ExpressionNode>> const& renderControllerList,
76:         ::HashedString                                                             renderControllerName
77:     );
78:
79:     MCAPI static void fireEventToPlayers(::HashedString const identifier, ::ClientLevel* level);
80:
81:     MCAPI static void frameUpdate(::FrameUpdateContext& frameUpdateContext, ::IClientInstance& client);
82:
83:     MCAPI static bool isAnySkinOfNameInitialized(::IClientInstance& client, ::std::string_view skinName);
84:
85:     MCAPI static void reload(::IClientInstance& client);
86:
87:     MCAPI static void remove(::IClientInstance& client, ::std::string const& skinName);
88:
89:     MCAPI static void shutdown(::IClientInstance& client);
90:
91:     MCAPI static void tick(::IClientInstance& client);
92:     // NOLINTEND
93:
94: public:
95:     // static variables
96:     // NOLINTBEGIN
97:     MCAPI static ::std::map<::HashedString, ::std::vector<::WeakEntityRef>>& mSkinIdToPlayersMap();
98:
99:     MCAPI static int& sPersonaSkinLodDistance();
100:     // NOLINTEND
101: };
```

## mc/client/model/Geometry.h

SHA256: `c2b5934eb78f2010ab6bd6be295c5c8b957e1b1b5a7d378f6c17ba3f6f167001`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/client/model/FitToFrame.h"
7: #include "mc/client/model/geom/Cube.h"
8: #include "mc/client/model/geom/TextureOffset.h"
9: #include "mc/deps/core/math/Vec2.h"
10: #include "mc/deps/core/math/Vec3.h"
11: #include "mc/deps/core/sem_ver/SemVersion.h"
12: #include "mc/resources/MinEngineVersion.h"
13: #include "mc/world/actor/player/SkinAdjustments.h"
14:
15: // auto generated forward declare list
16: // clang-format off
17: class JsonValueHierarchy;
18: class ModelPartLocator;
19: class SemVersionConstant;
20: struct TextureUVCoordinateSet;
21: namespace Json { class Value; }
22: // clang-format on
23:
24: class Geometry {
25: public:
26:     // Geometry inner types declare
27:     // clang-format off
28:     struct ItemDisplayTransform;
29:     struct Box;
30:     struct NodeVertex;
31:     struct NodePolyMesh;
32:     struct NodeTextureMesh;
33:     struct Node;
34:     // clang-format on
35:
36:     // Geometry inner types define
37:     struct ItemDisplayTransform {};
38:
39:     struct Box {
40:     public:
41:         // member variables
42:         // NOLINTBEGIN
43:         ::ll::TypedStorage<1, 1, bool>                                  mMirror;
44:         ::ll::TypedStorage<4, 12, ::Vec3>                               mFrom;
45:         ::ll::TypedStorage<4, 12, ::Vec3>                               mSize;
46:         ::ll::TypedStorage<4, 12, ::Vec3>                               mRotation;
47:         ::ll::TypedStorage<4, 12, ::Vec3>                               mPivot;
48:         ::ll::TypedStorage<8, 16, ::TextureOffset>                      mTex;
49:         ::ll::TypedStorage<4, 144, ::std::array<::Cube::FaceUVData, 6>> mFaceUVs;
50:         ::ll::TypedStorage<4, 4, float>                                 mInflate;
51:         ::ll::TypedStorage<1, 1, bool>                                  mUsesFaceUVs;
52:         // NOLINTEND
53:
54:     public:
55:         // member functions
56:         // NOLINTBEGIN
57:         MCNAPI void _boxFaceUVToJson(
58:             ::Json::Value&                      uvNode,
59:             uchar                               facing,
60:             ::std::string const&                faceName,
61:             ::std::vector<::std::string> const& materialInstanceList
62:         ) const;
63:         // NOLINTEND
64:     };
65:
66:     struct NodeVertex {
67:     public:
68:         // member variables
69:         // NOLINTBEGIN
70:         ::ll::TypedStorage<4, 4, uint> mPositionIndex;
71:         ::ll::TypedStorage<4, 4, uint> mNormalIndex;
72:         ::ll::TypedStorage<4, 4, uint> mUVIndex;
73:         // NOLINTEND
74:
75:     public:
76:         // member functions
77:         // NOLINTBEGIN
78:         MCNAPI void toJson(::Json::Value& root) const;
79:         // NOLINTEND
80:     };
81:
82:     struct NodePolyMesh {
83:     public:
84:         // member variables
85:         // NOLINTBEGIN
86:         ::ll::TypedStorage<8, 24, ::std::vector<::Vec3>>                                  mPositions;
87:         ::ll::TypedStorage<8, 24, ::std::vector<::Vec3>>                                  mNormals;
88:         ::ll::TypedStorage<8, 24, ::std::vector<::Vec2>>                                  mUVs;
89:         ::ll::TypedStorage<8, 24, ::std::vector<::std::array<::Geometry::NodeVertex, 3>>> mTris;
90:         ::ll::TypedStorage<8, 24, ::std::vector<::std::array<::Geometry::NodeVertex, 4>>> mQuads;
91:         ::ll::TypedStorage<1, 1, bool>                                                    mAreUVsNormalized;
92:         // NOLINTEND
93:
94:     public:
95:         // prevent constructor by default
96:         NodePolyMesh& operator=(NodePolyMesh const&);
97:         NodePolyMesh();
98:
99:     public:
100:         // member functions
101:         // NOLINTBEGIN
102:         MCNAPI NodePolyMesh(::Geometry::NodePolyMesh const&);
103:
104:         MCNAPI ~NodePolyMesh();
105:         // NOLINTEND
106:
107:     public:
108:         // constructor thunks
109:         // NOLINTBEGIN
110:         MCNAPI void* $ctor(::Geometry::NodePolyMesh const&);
111:         // NOLINTEND
112:
113:     public:
114:         // destructor thunk
115:         // NOLINTBEGIN
116:         MCNAPI void $dtor();
117:         // NOLINTEND
118:     };
119:
120:     struct NodeTextureMesh {
121:     public:
122:         // member variables
123:         // NOLINTBEGIN
124:         ::ll::TypedStorage<8, 32, ::std::string> mTextureName;
125:         ::ll::TypedStorage<4, 12, ::Vec3>        mPosition;
126:         ::ll::TypedStorage<4, 12, ::Vec3>        mLocalPivot;
127:         ::ll::TypedStorage<4, 12, ::Vec3>        mRotation;
128:         ::ll::TypedStorage<4, 12, ::Vec3>        mScale;
129:         ::ll::TypedStorage<1, 1, bool>           mUsePixelDepth;
130:         // NOLINTEND
131:     };
132:
133:     struct Node {
134:     public:
135:         // member variables
136:         // NOLINTBEGIN
137:         ::ll::TypedStorage<8, 16, ::std::set<::std::string>>                  mMixedCaseNames;
138:         ::ll::TypedStorage<1, 1, bool>                                        mMirror;
139:         ::ll::TypedStorage<1, 1, bool>                                        mNeverRender;
140:         ::ll::TypedStorage<4, 12, ::Vec3>                                     mPivot;
141:         ::ll::TypedStorage<4, 12, ::Vec3>                                     mRot;
142:         ::ll::TypedStorage<4, 12, ::Vec3>                                     mScale;
143:         ::ll::TypedStorage<4, 12, ::Vec3>                                     mBindPoseRotation;
144:         ::ll::TypedStorage<4, 4, float>                                       mInflate;
145:         ::ll::TypedStorage<1, 1, bool>                                        mPivotSubtractsParentPivot;
146:         ::ll::TypedStorage<8, 24, ::std::vector<::Geometry::Box>>             mBoxes;
147:         ::ll::TypedStorage<8, 32, ::std::string>                              mParentName;
148:         ::ll::TypedStorage<8, 32, ::std::string>                              mBoneBindingExpression;
149:         ::ll::TypedStorage<8, 24, ::std::vector<::ModelPartLocator>>          mLocators;
150:         ::ll::TypedStorage<8, 128, ::Geometry::NodePolyMesh>                  mMesh;
151:         ::ll::TypedStorage<8, 24, ::std::vector<::Geometry::NodeTextureMesh>> mTextureMeshes;
152:         ::ll::TypedStorage<1, 1, bool>                                        mDebug;
153:         ::ll::TypedStorage<4, 4, uint>                                        mSkinnedMeshGroupIdentifier;
154:         ::ll::TypedStorage<8, 24, ::SemVersion>                               mSourceFileVersion;
155:         ::ll::TypedStorage<8, 32, ::MinEngineVersion>                         mSourceMinEngineVersion;
156:         // NOLINTEND
157:
158:     public:
159:         // prevent constructor by default
160:         Node& operator=(Node const&);
161:         Node();
162:
163:     public:
164:         // member functions
165:         // NOLINTBEGIN
166:         MCNAPI Node(::Geometry::Node const&);
167:
168:         MCNAPI void addLocator(
169:             ::std::string const& name,
170:             ::std::string const& boneName,
171:             ::Vec3 const&        localOffset,
172:             bool                 ignoreInheritedScale,
173:             bool                 errorIfIdenticalLocatorAlreadyExists
174:         );
175:
176:         MCNAPI ~Node();
177:         // NOLINTEND
178:
179:     public:
180:         // constructor thunks
181:         // NOLINTBEGIN
182:         MCNAPI void* $ctor(::Geometry::Node const&);
183:         // NOLINTEND
184:
185:     public:
186:         // destructor thunk
187:         // NOLINTBEGIN
188:         MCNAPI void $dtor();
189:         // NOLINTEND
190:     };
191:
192: public:
193:     // member variables
194:     // NOLINTBEGIN
195:     ::ll::TypedStorage<4, 4, ::SkinAdjustments>                                mSkinAdjustments;
196:     ::ll::TypedStorage<4, 8, ::Vec2>                                           mRenderDim;
197:     ::ll::TypedStorage<4, 12, ::Vec3>                                          mRenderDimOffset;
198:     ::ll::TypedStorage<4, 12, ::Vec3>                                          mLeashOffset;
199:     ::ll::TypedStorage<4, 12, ::Vec3>                                          mScale;
200:     ::ll::TypedStorage<1, 1, bool>                                             mUseModelData;
201:     ::ll::TypedStorage<1, 1, bool>                                             mModified;
202:     ::ll::TypedStorage<8, 24, ::std::vector<::Geometry::ItemDisplayTransform>> mItemTransforms;
203:     ::ll::TypedStorage<1, 1, ::FitToFrame>                                     mFitGuiItemToFrame;
204:     ::ll::TypedStorage<4, 8, ::Vec2>                                           mTextureDimensions;
205:     ::ll::TypedStorage<8, 32, ::std::string>                                   mSourceFilePathWithExtension;
206:     ::ll::TypedStorage<8, 32, ::std::string>                                   mSerializableName;
207:     ::ll::TypedStorage<8, 16, ::std::map<::std::string, ::Geometry::Node>>     mNodes;
208:     ::ll::TypedStorage<8, 32, ::MinEngineVersion>                              mMinEngineVersion;
209:     ::ll::TypedStorage<1, 1, bool>                                             mIsFromBaseGamePack;
210:     ::ll::TypedStorage<8, 24, ::std::vector<::std::string>>                    mMaterialInstanceList;
211:     // NOLINTEND
212:
213: public:
214:     // member functions
215:     // NOLINTBEGIN
216:     MCNAPI void
217:     _parseBones(::JsonValueHierarchy const& root, bool applyBindPoseRotation, ::TextureUVCoordinateSet const& uvOffset);
218:
219:     MCNAPI void _parseBoxFaceUV(
220:         ::Geometry::Box&                box,
221:         ::Json::Value const&            uvNode,
222:         uchar                           facing,
223:         ::std::string const&            faceName,
224:         ::Vec2 const&                   defaultUVSize,
225:         ::TextureUVCoordinateSet const& uvOffset
226:     );
227:
228:     MCNAPI ::Geometry::Node const* getNode(::std::string_view name) const;
229:
230:     MCNAPI void toJson(::Json::Value& root) const;
231:     // NOLINTEND
232:
233: public:
234:     // static variables
235:     // NOLINTBEGIN
236:     MCNAPI static ::SemVersionConstant const& mDataDrivenEnderDragonSupportedVersion();
237:
238:     MCNAPI static ::SemVersionConstant const& mDataDrivenRenderingSupportedVersion();
239:
240:     MCNAPI static ::SemVersionConstant const& mDrownedParentFieldSupportedVersion();
241:
242:     MCNAPI static ::SemVersionConstant const& mParentFieldSupportedVersion();
243:     // NOLINTEND
244: };
```

## mc/client/model/GeometryGroup.h

SHA256: `b2da8462246458b8fdfa0b4702fa0d37d1ce2a98ba369ba7d67a25ef74acc0dd`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/string/HashedString.h"
7: #include "mc/deps/core/utility/EnableNonOwnerReferences.h"
8: #include "mc/deps/core/utility/NonOwnerPointer.h"
9: #include "mc/platform/threading/UniqueLock.h"
10: #include "mc/util/json_util/JsonSchemaObjectNode.h"
11:
12: // auto generated forward declare list
13: // clang-format off
14: class GeometryInfo;
15: class GeometryInheritanceTree;
16: class MinEngineVersion;
17: class ResourceLoadManager;
18: class ResourcePackManager;
19: class SemVersion;
20: class SemVersionConstant;
21: struct ModelParent;
22: struct TextureUVCoordinateSet;
23: namespace Json { class Value; }
24: namespace JsonUtil { class EmptyClass; }
25: // clang-format on
26:
27: class GeometryGroup : public ::Bedrock::EnableNonOwnerReferences,
28:                       public ::std::enable_shared_from_this<::GeometryGroup> {
29: public:
30:     // member variables
31:     // NOLINTBEGIN
32:     ::ll::TypedStorage<8, 64, ::std::unordered_map<::HashedString, ::std::shared_ptr<::GeometryInfo>>> mGeometries;
33:     ::ll::TypedStorage<8, 80, ::std::mutex>                                                            mGeometryLock;
34:     ::ll::TypedStorage<8, 8, int64 const> mResourceLoadTimeStamp;
35:     // NOLINTEND
36:
37: public:
38:     // virtual functions
39:     // NOLINTBEGIN
40:     virtual ~GeometryGroup() /*override*/ = default;
41:     // NOLINTEND
42:
43: public:
44:     // member functions
45:     // NOLINTBEGIN
46:     MCNAPI GeometryGroup();
47:
48:     MCNAPI ::std::shared_ptr<::GeometryInfo>
49:     _findOrAddGeometryInfo(::HashedString const& name, ::Bedrock::Threading::UniqueLock<::std::mutex>& geometryLock);
50:
51:     MCNAPI void _loadModelsAsync(
52:         ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager> resourceLoadManager,
53:         ::std::shared_ptr<::GeometryInheritanceTree>         inheritance,
54:         ::std::function<void(::std::weak_ptr<::GeometryGroup>, ::std::string const&, ::ModelParent const&)>
55:                                 loadModelFunction,
56:         ::std::function<void()> mainThreadCallback
57:     );
58:
59:     MCAPI void addGeometries(
60:         ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager> resourceLoadManager,
61:         ::Json::Value&                                       geometryData,
62:         ::MinEngineVersion const&                            minEngineVersion,
63:         ::std::function<void()>                              mainThreadCallback,
64:         bool                                                 isAsync
65:     );
66:
67:     MCAPI void loadGeometriesAsync(
68:         ::ResourcePackManager&                               resourcePackManager,
69:         ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager> resourceLoadManager,
70:         ::std::function<void(::std::weak_ptr<::GeometryGroup>, ::std::string const&, ::ModelParent const&)>
71:                                               loadModelFunction,
72:         ::std::function<void(::Json::Value&)> postLoadFixup
73:     );
74:
75:     MCAPI void loadModelPackFromStringSync(
76:         ::std::string const&      packName,
77:         ::std::string const&      content,
78:         ::MinEngineVersion const& minEngineVersion
79:     );
80:     // NOLINTEND
81:
82: public:
83:     // static functions
84:     // NOLINTBEGIN
85:     MCNAPI static ::std::shared_ptr<::JsonUtil::JsonSchemaObjectNode<::JsonUtil::EmptyClass, ::GeometryGroup>>
86:     _buildGeometryFileSchema_v1_21();
87:
88:     MCNAPI static ::std::shared_ptr<::JsonUtil::JsonSchemaObjectNode<::JsonUtil::EmptyClass, ::GeometryGroup>>
89:     _buildGeometryFileSchema_v1_26_40();
90:
91:     MCNAPI static void _buildInheritanceTree(
92:         ::std::string const&,
93:         ::std::string const&                  sourceFilePathWithExtension,
94:         ::Json::Value&                        value,
95:         ::MinEngineVersion const&             minEngineVersion,
96:         ::GeometryInheritanceTree&            inheritance,
97:         bool const                            isFromBaseGamePack,
98:         bool const                            requireMinecraftNamespace,
99:         ::std::function<void(::Json::Value&)> postLoadFixup
100:     );
101:
102:     MCNAPI static void _buildInheritanceTree(
103:         ::std::string const&                  fileName,
104:         ::std::string const&                  sourceFilePathWithExtension,
105:         ::std::string const&                  fileContent,
106:         ::MinEngineVersion const&             minEngineVersion,
107:         ::GeometryInheritanceTree&            inheritance,
108:         bool const                            isFromBaseGamePack,
109:         bool const                            requireMinecraftNamespace,
110:         ::std::function<void(::Json::Value&)> postLoadFixup
111:     );
112:
113:     MCAPI static bool checkVersionlessName(::std::string_view name, ::std::string_view versionlessGeoName);
114:
115:     MCAPI static bool isValidGeometryIdentifier(::Json::Value const& name);
116:
117:     MCAPI static bool isValidOptionalNamespaceGeometryIdentifier(::Json::Value const& name);
118:
119:     MCNAPI static void loadModel(
120:         ::std::weak_ptr<::GeometryGroup> weakGeometryGroup,
121:         ::std::string const&             pascalCaseName,
122:         ::ModelParent const&             mp
123:     );
124:
125:     MCNAPI static void loadModelExt(
126:         ::std::weak_ptr<::GeometryGroup> weakGeometryGroup,
127:         ::std::string const&             pascalCaseName,
128:         ::ModelParent const&             mp,
129:         int                              texw,
130:         int                              texh,
131:         ::TextureUVCoordinateSet const&  uvOffset,
132:         bool                             clearSkinAdjustmentsBitmask
133:     );
134:
135:     MCNAPI static void upgradeMirrorMemberToV1_12(::Json::Value& bone);
136:
137:     MCNAPI static bool upgradeToV1_19_30(
138:         ::Json::Value&            root,
139:         ::SemVersion const&       fileVersion,
140:         ::MinEngineVersion const& minEngineVersion,
141:         bool&                     hasBeenValidated
142:     );
143:
144:     MCNAPI static bool upgradeToV1_21(
145:         ::Json::Value&            root,
146:         ::SemVersion const&       fileVersion,
147:         ::MinEngineVersion const& minEngineVersion,
148:         bool&                     hasBeenValidated
149:     );
150:
151:     MCNAPI static bool upgradeToV1_26_40(
152:         ::Json::Value&            root,
153:         ::SemVersion const&       fileVersion,
154:         ::MinEngineVersion const& minEngineVersion,
155:         bool&                     hasBeenValidated
156:     );
157:     // NOLINTEND
158:
159: public:
160:     // static variables
161:     // NOLINTBEGIN
162:     MCNAPI static ::SemVersionConstant const& GEOMETRY_SCHEMA_V1_12();
163:
164:     MCNAPI static ::SemVersionConstant const& GEOMETRY_SCHEMA_V1_14();
165:
166:     MCNAPI static ::SemVersionConstant const& GEOMETRY_SCHEMA_V1_16();
167:
168:     MCNAPI static ::SemVersionConstant const& GEOMETRY_SCHEMA_V1_19_30();
169:
170:     MCNAPI static ::SemVersionConstant const& GEOMETRY_SCHEMA_V1_21();
171:
172:     MCNAPI static ::SemVersionConstant const& GEOMETRY_SCHEMA_V1_26_40();
173:
174:     MCNAPI static ::SemVersionConstant const& GEOMETRY_SCHEMA_V1_8();
175:
176:     MCNAPI static ::std::string const& ITEM_DISPLAY_TRANSFORMS_ID();
177:
178:     MCNAPI static ::std::string const& UV_ROTATION_DOC();
179:     // NOLINTEND
180:
181: public:
182:     // constructor thunks
183:     // NOLINTBEGIN
184:     MCNAPI void* $ctor();
185:     // NOLINTEND
186:
187: public:
188:     // vftables
189:     // NOLINTBEGIN
190:     MCNAPI static void** $vftable();
191:     // NOLINTEND
192: };
```

## mc/client/model/GeometryInfo.h

SHA256: `6e2fc51627d92258347d139a2f36b8e4f1a19a7be6155bf714d8a0dc6aeb8e52`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/string/HashedString.h"
7:
8: // auto generated forward declare list
9: // clang-format off
10: class Geometry;
11: // clang-format on
12:
13: class GeometryInfo {
14: public:
15:     // member variables
16:     // NOLINTBEGIN
17:     ::ll::TypedStorage<8, 48, ::HashedString>               mName;
18:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::Geometry>> mPtr;
19:     // NOLINTEND
20: };
```

## mc/client/model/GeometryPtr.h

SHA256: `64abf851f943fcfdba3b38bf2e911e689b44fb288d4078d7cf222e8e8b8d1ca3`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated forward declare list
6: // clang-format off
7: class GeometryGroup;
8: class GeometryInfo;
9: class HashedString;
10: // clang-format on
11:
12: class GeometryPtr {
13: public:
14:     // member variables
15:     // NOLINTBEGIN
16:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::GeometryInfo>> mGeometryInfoPtr;
17:     // NOLINTEND
18:
19: public:
20:     // prevent constructor by default
21:     GeometryPtr();
22:
23: public:
24:     // virtual functions
25:     // NOLINTBEGIN
26:     virtual ~GeometryPtr();
27:     // NOLINTEND
28:
29: public:
30:     // member functions
31:     // NOLINTBEGIN
32:     MCNAPI GeometryPtr(::GeometryGroup& group, ::HashedString const& name);
33:     // NOLINTEND
34:
35: public:
36:     // static variables
37:     // NOLINTBEGIN
38:     MCNAPI static ::GeometryPtr const& NONE();
39:     // NOLINTEND
40:
41: public:
42:     // constructor thunks
43:     // NOLINTBEGIN
44:     MCNAPI void* $ctor(::GeometryGroup& group, ::HashedString const& name);
45:     // NOLINTEND
46:
47: public:
48:     // destructor thunk
49:     // NOLINTBEGIN
50:     MCNAPI void $dtor();
51:     // NOLINTEND
52:
53: public:
54:     // vftables
55:     // NOLINTBEGIN
56:     MCNAPI static void** $vftable();
57:     // NOLINTEND
58: };
```

## mc/client/network/IPersonaNetworkHandlerDelegate.h

SHA256: `fb69051fae5ff4a86537ad82acfe70831c0dc263556bf0d1297de1820fad171b`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/client/network/AppearanceFetchMode.h"
7: #include "mc/deps/core/utility/NonOwnerPointer.h"
8:
9: // auto generated forward declare list
10: // clang-format off
11: class Actor;
12: class IClientInstance;
13: class ILevel;
14: class PersonaAppearance;
15: class SerializedSkinRef;
16: namespace mce { class UUID; }
17: // clang-format on
18:
19: class IPersonaNetworkHandlerDelegate {
20: public:
21:     // virtual functions
22:     // NOLINTBEGIN
23:     virtual ~IPersonaNetworkHandlerDelegate() = default;
24:
25:     virtual void setClientLevel(::Bedrock::NonOwnerPointer<::ILevel> clientLevel) = 0;
26:
27:     virtual void onTick(::IClientInstance& client) = 0;
28:
29:     virtual void onEntityRemoved(::Actor& entity) = 0;
30:
31:     virtual void onLevelDestruction() = 0;
32:
33:     virtual void addSkinToQueue(
34:         ::mce::UUID const&         playerId,
35:         ::SerializedSkinRef const& serializedSkin,
36:         ::std::string const&       playFabId,
37:         ::AppearanceFetchMode      appearanceFetchMode
38:     ) = 0;
39:
40:     virtual void onPlayerListed(::mce::UUID const& playerId, ::std::string const& playFabId) = 0;
41:
42:     virtual void onPlayerUnlisted(::mce::UUID const& playerId) = 0;
43:
44:     virtual ::PersonaAppearance const* tryGetRemoteAppearance(::mce::UUID const& playerId) const = 0;
45:
46:     virtual void eraseSessionPersona(::mce::UUID const& playerId) = 0;
47:     // NOLINTEND
48: };
```

## mc/client/network/PersonaNetworkHandlerDelegate.h

SHA256: `ef768c8118f03993e17c4bd77cc57a850d83c74bdc00c9d14afc4013ddb772c5`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/client/network/AppearanceFetchMode.h"
7: #include "mc/client/network/IPersonaNetworkHandlerDelegate.h"
8: #include "mc/client/network/PersonaSessionManager.h"
9: #include "mc/client/persona/character/PersonaAppearance.h"
10: #include "mc/deps/core/utility/NonOwnerPointer.h"
11: #include "mc/platform/UUID.h"
12:
13: // auto generated forward declare list
14: // clang-format off
15: class Actor;
16: class IClientInstance;
17: class ILevel;
18: class IMinecraftEventing;
19: class PersonaService;
20: class SerializedSkinRef;
21: class SkinProcessingRequest;
22: namespace mce { struct Image; }
23: // clang-format on
24:
25: class PersonaNetworkHandlerDelegate : public ::IPersonaNetworkHandlerDelegate {
26: public:
27:     // PersonaNetworkHandlerDelegate inner types declare
28:     // clang-format off
29:     struct RemoteAppearance;
30:     // clang-format on
31:
32:     // PersonaNetworkHandlerDelegate inner types define
33:     struct RemoteAppearance {
34:     public:
35:         // member variables
36:         // NOLINTBEGIN
37:         ::ll::TypedStorage<8, 32, ::std::string>                          mPlayFabId;
38:         ::ll::TypedStorage<4, 4, uint>                                    mRequestId;
39:         ::ll::TypedStorage<8, 1088, ::std::optional<::PersonaAppearance>> mAppearance;
40:         // NOLINTEND
41:     };
42:
43: public:
44:     // member variables
45:     // NOLINTBEGIN
46:     ::ll::TypedStorage<8, 80, ::PersonaSessionManager>                                   mPersonaSessionManager;
47:     ::ll::TypedStorage<8, 24, ::Bedrock::NonOwnerPointer<::PersonaService>>              mPersonaService;
48:     ::ll::TypedStorage<8, 24, ::Bedrock::NonOwnerPointer<::IMinecraftEventing>>          mEventing;
49:     ::ll::TypedStorage<1, 1, schar>                                                      mClientSubId;
50:     ::ll::TypedStorage<8, 24, ::std::vector<::std::shared_ptr<::SkinProcessingRequest>>> mPendingPersonaSkinsToProcess;
51:     ::ll::TypedStorage<8, 24, ::std::vector<::std::shared_ptr<::SkinProcessingRequest>>> mPendingLegacySkinsToProcess;
52:     ::ll::TypedStorage<8, 24, ::std::vector<::std::shared_ptr<::SkinProcessingRequest>>> mSkinsCurrentlyProcessing;
53:     ::ll::TypedStorage<8, 64, ::std::unordered_map<::mce::UUID, ::PersonaNetworkHandlerDelegate::RemoteAppearance>>
54:                                                                        mRemoteAppearances;
55:     ::ll::TypedStorage<4, 4, uint>                                     mAppearanceRequestIdCount;
56:     ::ll::TypedStorage<8, 64, ::std::unordered_map<::mce::UUID, uint>> mLastSkinRequestId;
57:     ::ll::TypedStorage<4, 4, uint>                                     mSkinsRemainingToProcess;
58:     ::ll::TypedStorage<8, 8, ::std::chrono::steady_clock::time_point>  mLastSkinBeganProcessingTimePoint;
59:     ::ll::TypedStorage<4, 4, uint>                                     mSkinRequestIdCount;
60:     ::ll::TypedStorage<8, 24, ::Bedrock::NonOwnerPointer<::ILevel>>    mClientLevel;
61:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<bool>>                 mExistanceTracker;
62:     // NOLINTEND
63:
64: public:
65:     // prevent constructor by default
66:     PersonaNetworkHandlerDelegate();
67:
68: public:
69:     // virtual functions
70:     // NOLINTBEGIN
71:     virtual void setClientLevel(::Bedrock::NonOwnerPointer<::ILevel> clientLevel) /*override*/;
72:
73:     virtual void onTick(::IClientInstance& client) /*override*/;
74:
75:     virtual void onEntityRemoved(::Actor& entity) /*override*/;
76:
77:     virtual void onLevelDestruction() /*override*/;
78:
79:     virtual void addSkinToQueue(
80:         ::mce::UUID const&         playerId,
81:         ::SerializedSkinRef const& serializedSkin,
82:         ::std::string const&       playFabId,
83:         ::AppearanceFetchMode      appearanceFetchMode
84:     ) /*override*/;
85:
86:     virtual void onPlayerListed(::mce::UUID const& playerId, ::std::string const& playFabId) /*override*/;
87:
88:     virtual void onPlayerUnlisted(::mce::UUID const& playerId) /*override*/;
89:
90:     virtual ::PersonaAppearance const* tryGetRemoteAppearance(::mce::UUID const& playerId) const /*override*/;
91:
92:     virtual void eraseSessionPersona(::mce::UUID const& playerId) /*override*/;
93:     // NOLINTEND
94:
95: public:
96:     // member functions
97:     // NOLINTBEGIN
98:     MCNAPI PersonaNetworkHandlerDelegate(
99:         ::PersonaSessionManager&&                                  personaSessionManager,
100:         ::Bedrock::NotNullNonOwnerPtr<::PersonaService> const&     service,
101:         ::Bedrock::NotNullNonOwnerPtr<::IMinecraftEventing> const& eventing,
102:         schar                                                      clientSubId
103:     );
104:
105:     MCNAPI void _applyPlayerSkin(
106:         ::IClientInstance&             client,
107:         ::SkinProcessingRequest const& skinRequest,
108:         ::SerializedSkinRef const&     serializableSkin,
109:         ::mce::Image const*            skinImage,
110:         ::mce::Image const*            capeImage
111:     );
112:
113:     MCNAPI void _enqueuePlayerSkins(
114:         ::IClientInstance&                                         client,
115:         ::std::vector<::std::shared_ptr<::SkinProcessingRequest>>& skinQueue
116:     );
117:
118:     MCNAPI void _fetchLodSkinTexture(
119:         ::IClientInstance&    client,
120:         ::mce::UUID const&    playerId,
121:         uint                  requestId,
122:         ::std::string const&  playFabId,
123:         ::std::string         skinName,
124:         ::std::string const&  profileHash,
125:         ::std::weak_ptr<bool> weakExistance
126:     );
127:
128:     MCNAPI void _processPersonaSkin(
129:         ::IClientInstance&                         client,
130:         ::PersonaAppearance const&                 appearance,
131:         ::std::shared_ptr<::SkinProcessingRequest> skinRequest
132:     );
133:
134:     MCNAPI void
135:     _queueAppearanceFetch(::mce::UUID const& playerId, ::std::string const& playFabId, ::AppearanceFetchMode mode);
136:
137:     MCNAPI void _removeOldSkinProcessRequests(::mce::UUID const& playerId);
138:     // NOLINTEND
139:
140: public:
141:     // static functions
142:     // NOLINTBEGIN
143:     MCNAPI static bool _findAndRemovePendingSkinRequests(
144:         ::mce::UUID const&                                         playerClientId,
145:         ::std::vector<::std::shared_ptr<::SkinProcessingRequest>>& pendingQueueToSearch
146:     );
147:     // NOLINTEND
148:
149: public:
150:     // constructor thunks
151:     // NOLINTBEGIN
152:     MCNAPI void* $ctor(
153:         ::PersonaSessionManager&&                                  personaSessionManager,
154:         ::Bedrock::NotNullNonOwnerPtr<::PersonaService> const&     service,
155:         ::Bedrock::NotNullNonOwnerPtr<::IMinecraftEventing> const& eventing,
156:         schar                                                      clientSubId
157:     );
158:     // NOLINTEND
159:
160: public:
161:     // virtual function thunks
162:     // NOLINTBEGIN
163:     MCNAPI void $setClientLevel(::Bedrock::NonOwnerPointer<::ILevel> clientLevel);
164:
165:     MCNAPI void $onTick(::IClientInstance& client);
166:
167:     MCNAPI void $onEntityRemoved(::Actor& entity);
168:
169:     MCNAPI void $onLevelDestruction();
170:
171:     MCNAPI void $addSkinToQueue(
172:         ::mce::UUID const&         playerId,
173:         ::SerializedSkinRef const& serializedSkin,
174:         ::std::string const&       playFabId,
175:         ::AppearanceFetchMode      appearanceFetchMode
176:     );
177:
178:     MCNAPI void $onPlayerListed(::mce::UUID const& playerId, ::std::string const& playFabId);
179:
180:     MCNAPI void $onPlayerUnlisted(::mce::UUID const& playerId);
181:
182:     MCNAPI ::PersonaAppearance const* $tryGetRemoteAppearance(::mce::UUID const& playerId) const;
183:
184:     MCNAPI void $eraseSessionPersona(::mce::UUID const& playerId);
185:     // NOLINTEND
186: };
```

## mc/client/network/SkinProcessingRequest.h

SHA256: `0c9e2b1d504f76172f4ce82beb0a948d9596511f0a17546f3af3b7f6599105ba`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/platform/UUID.h"
7: #include "mc/world/actor/player/SerializedSkinRef.h"
8:
9: class SkinProcessingRequest {
10: public:
11:     // member variables
12:     // NOLINTBEGIN
13:     ::ll::TypedStorage<8, 16, ::mce::UUID>         mPlayerId;
14:     ::ll::TypedStorage<8, 16, ::SerializedSkinRef> mSkin;
15:     ::ll::TypedStorage<8, 32, ::std::string>       mPlayFabId;
16:     ::ll::TypedStorage<4, 4, uint>                 mRequestId;
17:     // NOLINTEND
18: };
```

## mc/client/persona/character/PersonaAppearance.h

SHA256: `8e928226393e37adb0ad868f56e24ae5f85ffc20189622c948528089ccdd4c0e`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/client/persona/PieceHandle.h"
7: #include "mc/deps/core/math/Color.h"
8: #include "mc/deps/shared_types/persona/ArmSizeType.h"
9: #include "mc/deps/shared_types/persona/PieceType.h"
10:
11: // auto generated forward declare list
12: // clang-format off
13: class SemVersion;
14: class TintMapColor;
15: namespace Json { class Value; }
16: // clang-format on
17:
18: class PersonaAppearance {
19: public:
20:     // PersonaAppearance inner types define
21:     enum class EmoteWheelIndicie : int {};
22:
23:     using ArmSizeType = ::SharedTypes::persona::ArmSizeType;
24:
25:     using EmoteWheel = ::std::array<::persona::PieceHandle, 4>;
26:
27:     using PieceTintMap = ::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor>;
28:
29:     using PieceVector = ::std::vector<::persona::PieceHandle>;
30:
31: public:
32:     // member variables
33:     // NOLINTBEGIN
34:     ::ll::TypedStorage<8, 24, ::std::vector<::persona::PieceHandle>>    mPieceVector;
35:     ::ll::TypedStorage<8, 24, ::std::vector<::std::string>>             mUnsupportedPieces;
36:     ::ll::TypedStorage<8, 864, ::std::array<::persona::PieceHandle, 4>> mEmoteWheel;
37:     ::ll::TypedStorage<1, 1, ::SharedTypes::persona::ArmSizeType>       mArmSizeType;
38:     ::ll::TypedStorage<1, 1, ::SharedTypes::persona::ArmSizeType>       mCustomSkinArmSize;
39:     ::ll::TypedStorage<8, 64, ::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor>> mPieceTintColors;
40:     ::ll::TypedStorage<4, 16, ::mce::Color>                                                            mSkinColor;
41:     ::ll::TypedStorage<8, 32, ::std::string> mEncodedClassicSkinImage;
42:     ::ll::TypedStorage<8, 32, ::std::string> mSerializedLockedClassicSkin;
43:     ::ll::TypedStorage<1, 1, bool>           mUseClassicSkin;
44:     ::ll::TypedStorage<1, 1, bool>           mAllowUnownedPieces;
45:     ::ll::TypedStorage<1, 1, bool>           mSaveSerializedLockedClassicSkin;
46:     ::ll::TypedStorage<1, 1, bool>           mSaveSerializedUseClassicSkin;
47:     ::ll::TypedStorage<1, 1, bool>           mSerializedUseClassicSkin;
48:     // NOLINTEND
49:
50: public:
51:     // virtual functions
52:     // NOLINTBEGIN
53:     virtual ~PersonaAppearance();
54:     // NOLINTEND
55:
56: public:
57:     // member functions
58:     // NOLINTBEGIN
59:     MCNAPI PersonaAppearance();
60:
61:     MCNAPI explicit PersonaAppearance(::persona::PieceHandle&& legacyPiece);
62:
63:     MCNAPI PersonaAppearance(::PersonaAppearance const& other);
64:
65:     MCNAPI PersonaAppearance(::PersonaAppearance&& rhs);
66:
67:     MCNAPI PersonaAppearance(
68:         ::std::vector<::persona::PieceHandle> const&                                   pieceList,
69:         ::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor> const& tintMap,
70:         ::mce::Color const&                                                            skinColor,
71:         ::SharedTypes::persona::ArmSizeType const&                                     armSizeType
72:     );
73:
74:     MCNAPI PersonaAppearance(
75:         ::std::vector<::persona::PieceHandle> const&                                   pieceList,
76:         ::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor> const& tintMap,
77:         ::mce::Color const&                                                            skinColor,
78:         ::SharedTypes::persona::ArmSizeType const&                                     armSizeType,
79:         ::std::array<::persona::PieceHandle, 4> const&                                 emoteWheel
80:     );
81:
82:     MCNAPI bool _doesSerializedPieceContainFlag(::Json::Value const& serializedPiece, char const flagToCheckFor) const;
83:
84:     MCNAPI ::std::string _getSerializedPieceIdNoFlags(::Json::Value const& serializedPiece);
85:
86:     MCNAPI bool _hasEmote(::std::string const& pieceId) const;
87:
88:     MCNAPI void _preHandleSettingPiece(::SharedTypes::persona::PieceType pieceTypeBeingSet);
89:
90:     MCNAPI void copyEquivalentGroupFrom(::PersonaAppearance const& source, ::SharedTypes::persona::PieceType pieceType);
91:
92:     MCNAPI bool fillFromJSON(::SemVersion const& version, ::Json::Value const& appearanceInfo);
93:
94:     MCNAPI bool getAllowUnownedPieces() const;
95:
96:     MCNAPI int getEmoteWheelIndex(::std::string const& pieceId) const;
97:
98:     MCNAPI ::persona::PieceHandle const& getEquivalentPiece(::SharedTypes::persona::PieceType pieceType) const;
99:
100:     MCNAPI ::persona::PieceHandle const& getPiece(::std::string const& pieceId) const;
101:
102:     MCNAPI ::persona::PieceHandle const& getPiece(::SharedTypes::persona::PieceType pieceType) const;
103:
104:     MCNAPI bool isAnyEmoteSlotSet() const;
105:
106:     MCNAPI bool isEmoteWheelEqual(::PersonaAppearance const& rhs) const;
107:
108:     MCNAPI bool isPhysicalTraitEqual(::PersonaAppearance const& rhs) const;
109:
110:     MCNAPI bool isPieceVectorEqual(::PersonaAppearance const& rhs) const;
111:
112:     MCNAPI bool isPieceVectorExcludingClassicSkinEqual(::PersonaAppearance const& rhs) const;
113:
114:     MCNAPI bool isTintEqual(::PersonaAppearance const& rhs) const;
115:
116:     MCNAPI ::PersonaAppearance& operator=(::PersonaAppearance const& rhs);
117:
118:     MCNAPI ::PersonaAppearance& operator=(::PersonaAppearance&& rhs);
119:
120:     MCNAPI bool removeEmotesWithId(::std::string const& emoteId);
121:
122:     MCNAPI void removeEquivalentPieces(::SharedTypes::persona::PieceType pieceType);
123:
124:     MCNAPI void setCustomSkinEncoded(::std::string&& encodedSkin);
125:
126:     MCNAPI void setEmote(int emoteWheelSlot, ::persona::PieceHandle const& newEmote);
127:
128:     MCNAPI void setPiece(::persona::PieceHandle const& newPiece);
129:
130:     MCNAPI void setTintMapColor(::SharedTypes::persona::PieceType pieceType, ::mce::Color const& color, ushort channel);
131:
132:     MCNAPI ::Json::Value toJSONObject(bool allowInvalid, bool includeUnsupported) const;
133:     // NOLINTEND
134:
135: public:
136:     // static functions
137:     // NOLINTBEGIN
138:     MCNAPI static bool _isSerializedPieceEmpty(::Json::Value const& serializedPiece);
139:     // NOLINTEND
140:
141: public:
142:     // constructor thunks
143:     // NOLINTBEGIN
144:     MCNAPI void* $ctor();
145:
146:     MCNAPI void* $ctor(::persona::PieceHandle&& legacyPiece);
147:
148:     MCNAPI void* $ctor(::PersonaAppearance const& other);
149:
150:     MCNAPI void* $ctor(::PersonaAppearance&& rhs);
151:
152:     MCNAPI void* $ctor(
153:         ::std::vector<::persona::PieceHandle> const&                                   pieceList,
154:         ::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor> const& tintMap,
155:         ::mce::Color const&                                                            skinColor,
156:         ::SharedTypes::persona::ArmSizeType const&                                     armSizeType
157:     );
158:
159:     MCNAPI void* $ctor(
160:         ::std::vector<::persona::PieceHandle> const&                                   pieceList,
161:         ::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor> const& tintMap,
162:         ::mce::Color const&                                                            skinColor,
163:         ::SharedTypes::persona::ArmSizeType const&                                     armSizeType,
164:         ::std::array<::persona::PieceHandle, 4> const&                                 emoteWheel
165:     );
166:     // NOLINTEND
167:
168: public:
169:     // destructor thunk
170:     // NOLINTBEGIN
171:     MCNAPI void $dtor();
172:     // NOLINTEND
173:
174: public:
175:     // vftables
176:     // NOLINTBEGIN
177:     MCNAPI static void** $vftable();
178:     // NOLINTEND
179: };
```

## mc/client/persona/ClientSkinInfoData.h

SHA256: `8b825433263fc20de83e93e4688543c122a81cb5951b5f145a50ddbac18fb9d4`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/common/SubClientId.h"
7: #include "mc/deps/core/image/Image.h"
8: #include "mc/deps/minecraft_renderer/renderer/BedrockTexture.h"
9: #include "mc/world/actor/player/SkinInfoData.h"
10:
11: // auto generated forward declare list
12: // clang-format off
13: class SerializedSkinRef;
14: // clang-format on
15:
16: class ClientSkinInfoData : public ::SkinInfoData {
17: public:
18:     // member variables
19:     // NOLINTBEGIN
20:     ::ll::TypedStorage<1, 1, ::SubClientId>                    mSubClientId;
21:     ::ll::TypedStorage<8, 48, ::BedrockTexture>                mSkinTexture;
22:     ::ll::TypedStorage<8, 24, ::std::vector<::BedrockTexture>> mSkinAnimatedTextures;
23:     ::ll::TypedStorage<8, 48, ::BedrockTexture>                mCapeTexture;
24:     ::ll::TypedStorage<8, 48, ::mce::Image>                    mLodSkinImage;
25:     ::ll::TypedStorage<8, 48, ::BedrockTexture>                mLodSkinTexture;
26:     ::ll::TypedStorage<8, 32, ::std::string>                   mLodSkinProfileHash;
27:     ::ll::TypedStorage<1, 1, bool>                             mValid;
28:     // NOLINTEND
29:
30: public:
31:     // virtual functions
32:     // NOLINTBEGIN
33:     virtual ~ClientSkinInfoData() /*override*/;
34:
35:     virtual void updateSkin(
36:         ::SerializedSkinRef const& skin,
37:         ::mce::Image const*        skinData,
38:         ::mce::Image const*        capeData
39:     ) /*override*/;
40:
41:     virtual bool hasValidTexture() /*override*/;
42:     // NOLINTEND
43:
44: public:
45:     // member functions
46:     // NOLINTBEGIN
47:     MCAPI ClientSkinInfoData();
48:
49:     MCAPI void setSkinAnimatedTextures(::std::vector<::BedrockTexture>&& newTextures);
50:
51:     MCAPI bool trySetLodSkinImage(::mce::Image&& image, ::std::string const& profileHash);
52:
53:     MCAPI void unload();
54:     // NOLINTEND
55:
56: public:
57:     // constructor thunks
58:     // NOLINTBEGIN
59:     MCAPI void* $ctor();
60:     // NOLINTEND
61:
62: public:
63:     // destructor thunk
64:     // NOLINTBEGIN
65:     MCAPI void $dtor();
66:     // NOLINTEND
67:
68: public:
69:     // virtual function thunks
70:     // NOLINTBEGIN
71:     MCAPI void $updateSkin(::SerializedSkinRef const& skin, ::mce::Image const* skinData, ::mce::Image const* capeData);
72:
73:     MCAPI bool $hasValidTexture();
74:     // NOLINTEND
75:
76: public:
77:     // vftables
78:     // NOLINTBEGIN
79:     MCNAPI static void** $vftable();
80:     // NOLINTEND
81: };
```

## mc/client/persona/Skin.h

SHA256: `e7bdab95ef3a2e3dc3682efe35f16e1da1ac6131a6f9a464ac46d1b5a45f50a7`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/file/PathBuffer.h"
7: #include "mc/deps/core/resource/ResourceLocation.h"
8: #include "mc/deps/core/utility/NonOwnerPointer.h"
9: #include "mc/deps/core_graphics/file_watcher/FileWatcherHandle.h"
10: #include "mc/world/actor/player/SerializedSkinRef.h"
11:
12: // auto generated forward declare list
13: // clang-format off
14: class MinecraftGraphics;
15: class SkinPack;
16: struct FileWatcherUpdate;
17: namespace Core { class Path; }
18: namespace mce { struct Image; }
19: // clang-format on
20:
21: class Skin {
22: public:
23:     // Skin inner types define
24:     enum class SkinType : int {};
25:
26: public:
27:     // member variables
28:     // NOLINTBEGIN
29:     ::ll::TypedStorage<8, 32, ::Core::PathBuffer<::std::string>>      mSkinTextureName;
30:     ::ll::TypedStorage<8, 8, ::SkinPack const*>                       mSkinPack;
31:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::FileWatcherUpdate>> mFileWatcherUpdate;
32:     ::ll::TypedStorage<8, 32, ::std::string>                          mName;
33:     ::ll::TypedStorage<8, 32, ::std::string>                          mLocName;
34:     ::ll::TypedStorage<8, 32, ::std::string>                          mSerializableName;
35:     ::ll::TypedStorage<8, 32, ::std::string>                          mSerializableLegacyName;
36:     ::ll::TypedStorage<8, 32, ::Core::PathBuffer<::std::string>>      mCapeTextureName;
37:     ::ll::TypedStorage<8, 56, ::ResourceLocation>                     mSkinImageLocation;
38:     ::ll::TypedStorage<8, 56, ::ResourceLocation>                     mCapeImageLocation;
39:     ::ll::TypedStorage<8, 56, ::ResourceLocation>                     mAnimationsLocation;
40:     ::ll::TypedStorage<8, 56, ::ResourceLocation>                     mAnimationControllersLocation;
41:     ::ll::TypedStorage<4, 4, ::Skin::SkinType>                        mSkinType;
42:     ::ll::TypedStorage<8, 16, ::mce::FileWatcherHandle>               mSkinFileWatcherHandle;
43:     ::ll::TypedStorage<8, 16, ::mce::FileWatcherHandle>               mCapeFileWatcherHandle;
44:     ::ll::TypedStorage<4, 4, int>                                     mSkinIndex;
45:     ::ll::TypedStorage<8, 8, ::std::chrono::steady_clock::time_point> mLastUpdated;
46:     ::ll::TypedStorage<1, 1, bool>                                    mIsCapeOnClassicSkin;
47:     ::ll::TypedStorage<8, 32, ::std::string>                          mCapeId;
48:     ::ll::TypedStorage<8, 16, ::SerializedSkinRef>                    mSerializedSkin;
49:     // NOLINTEND
50:
51: public:
52:     // prevent constructor by default
53:     Skin& operator=(Skin const&);
54:     Skin();
55:
56: public:
57:     // member functions
58:     // NOLINTBEGIN
59:     MCNAPI Skin(::Skin const& rhs);
60:
61:     MCNAPI Skin(::Skin&& rhs);
62:
63:     MCNAPI Skin(
64:         ::SkinPack&          skinPack,
65:         ::std::string const& name,
66:         ::Core::Path const&  skinTextureName,
67:         ::Core::Path const&  capeTextureName,
68:         ::std::string const& skinTypeName,
69:         ::SerializedSkinRef  skinInfo,
70:         int                  skinIndex
71:     );
72:
73:     MCNAPI ::mce::Image const*
74:     getCapeImage(::Bedrock::NotNullNonOwnerPtr<::MinecraftGraphics> const& minecraftGraphics, bool isPlayer) const;
75:
76:     MCNAPI ::std::string getNameWithCapeIdAppended() const;
77:
78:     MCNAPI ::mce::Image const*
79:     getSkinImage(::Bedrock::NotNullNonOwnerPtr<::MinecraftGraphics> const& minecraftGraphics) const;
80:
81:     MCNAPI bool isCustomSkin() const;
82:
83:     MCNAPI void setCapeTextureName(::std::string const& capeId, ::std::string const& capeTextureName);
84:
85:     MCNAPI ~Skin();
86:     // NOLINTEND
87:
88: public:
89:     // constructor thunks
90:     // NOLINTBEGIN
91:     MCNAPI void* $ctor(::Skin const& rhs);
92:
93:     MCNAPI void* $ctor(::Skin&& rhs);
94:
95:     MCNAPI void* $ctor(
96:         ::SkinPack&          skinPack,
97:         ::std::string const& name,
98:         ::Core::Path const&  skinTextureName,
99:         ::Core::Path const&  capeTextureName,
100:         ::std::string const& skinTypeName,
101:         ::SerializedSkinRef  skinInfo,
102:         int                  skinIndex
103:     );
104:     // NOLINTEND
105:
106: public:
107:     // destructor thunk
108:     // NOLINTBEGIN
109:     MCNAPI void $dtor();
110:     // NOLINTEND
111: };
```

## mc/client/persona/SkinRepository.h

SHA256: `aeba4b06c13781703eea52aca20b5071c28319fe9fe90b511148043c8afc3d2b`

```cpp
74:         ::ll::TypedStorage<8, 24, ::SemVersion>                       mVersion;
75:         ::ll::TypedStorage<1, 1, ::SkinRepository::SkinPackLoadState> mState;
76:         ::ll::TypedStorage<4, 4, uint>                                mPinCount;
77:         ::ll::TypedStorage<8, 8, uint64>                              mPinGeneration;
78:         ::ll::TypedStorage<8, 8, ::std::unique_ptr<::SkinPack>>       mSkinPack;
79:         ::ll::TypedStorage<
89:         MCNAPI void markLoaded(::std::unique_ptr<::SkinPack> skinPack);
97:         ::ll::TypedStorage<8, 16, ::std::weak_ptr<bool>>                     mExistenceTracker;
98:         ::ll::TypedStorage<8, 64, ::std::function<void(::mce::UUID const&)>> mCallback;
113:     ::ll::TypedStorage<8, 16, ::std::weak_ptr<::mce::TextureGroup>>                               mTextureGroup;
114:     ::ll::TypedStorage<8, 24, ::Bedrock::NotNullNonOwnerPtr<::IResourcePackRepository>>           mPackRepository;
115:     ::ll::TypedStorage<8, 24, ::Bedrock::NotNullNonOwnerPtr<::IPackManifestFactory>>              mManifestFactory;
116:     ::ll::TypedStorage<8, 24, ::Bedrock::NotNullNonOwnerPtr<::IPackSourceFactory>>                mPackSourceFactory;
117:     ::ll::TypedStorage<8, 24, ::Bedrock::NotNullNonOwnerPtr<::IEntitlementManager>>               mEntitlementManager;
118:     ::ll::TypedStorage<8, 24, ::Bedrock::NotNullNonOwnerPtr<::IContentKeyProvider const>>         mKeyProvider;
119:     ::ll::TypedStorage<8, 24, ::Bedrock::NotNullNonOwnerPtr<::Core::FilePathManager>>             mFilePathManager;
120:     ::ll::TypedStorage<8, 64, ::std::unordered_map<::mce::UUID, ::SkinRepository::SkinPackEntry>> mPackEntryMap;
121:     ::ll::TypedStorage<8, 16, ::std::list<::mce::UUID>>                                           mLoadedPackLru;
122:     ::ll::TypedStorage<1, 1, bool>                                                                mLoadedPackLruDirty;
123:     ::ll::TypedStorage<8, 8, uint64>                                                              mMaxLoadedSkinPacks;
124:     ::ll::TypedStorage<8, 8, uint64>                                                              mNextPinGeneration;
125:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::PackSource>>                                     mAllSkinPacksSource;
126:     ::ll::TypedStorage<8, 8, ::DirectoryPackSource*>                                     mPremiumSkinPackSource;
127:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::SkinPackDiskLRUIndex>>                  mSkinPackDiskLRUIndex;
128:     ::ll::TypedStorage<1, 1, bool>                                                       mAutoEvictionEnabled;
129:     ::ll::TypedStorage<8, 192, ::persona::PackEvictionState>                             mEvictionState;
130:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::Pack>>                                 mLoadingPack;
131:     ::ll::TypedStorage<8, 24, ::std::vector<::gsl::not_null<::std::shared_ptr<::Pack>>>> mPendingLoads;
132:     ::ll::TypedStorage<8, 64, ::std::function<void(bool, ::std::string)>>                mOnPickSkin;
133:     ::ll::TypedStorage<1, 1, bool>                                                       mIsPickingSkin;
134:     ::ll::TypedStorage<8, 16, ::std::weak_ptr<::IToastManager>>                          mToastManager;
135:     ::ll::TypedStorage<8, 24, ::std::vector<::SkinRepository::LoadListener>>             mLoadListeners;
136:     ::ll::TypedStorage<1, 1, bool>                                                       mInitialized;
137:     ::ll::TypedStorage<8, 16, ::Bedrock::Threading::Async<void>>                         mLocRefreshTask;
138:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::TaskGroup>>                             mTaskGroup;
139:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::TaskGroup>>                             mDiskTaskGroup;
149:     virtual ~SkinRepository() /*override*/ = default;
153:     virtual ::Core::PathBuffer<::std::string> getCustomSkinDirectoryPath() const /*override*/;
155:     virtual ::std::optional<::Core::PathBuffer<::std::string>> getSharedCustomSkinDirectoryPath() const /*override*/;
164:     virtual bool importSkinPack(::gsl::not_null<::std::shared_ptr<::Pack>> pack, bool isTitleLocked) /*override*/;
166:     virtual bool loadCustomSkin(
171:     virtual bool tryLoadSkinPack(::mce::UUID const& packId, bool shouldNotifyPlayer) /*override*/;
173:     virtual bool loadSkinPack(::mce::UUID const& packId) /*override*/;
175:     virtual void loadSkinPackAsync(::mce::UUID const& packId, ::SkinPackMeta const& metadata) /*override*/;
177:     virtual void unloadAndDeleteSkinPack(::mce::UUID const& packId) /*override*/;
179:     virtual void unloadAndDeleteSkinPackForReimport(::mce::UUID const& packId) /*override*/;
183:     virtual ::std::vector<::Pack const*> const getKnownSkinPacks() const /*override*/;
185:     virtual ::std::vector<::Pack const*> const getKnownSkinPacksInPackage() const /*override*/;
187:     virtual ::std::vector<::Pack const*> const getKnownSkinPacksInUserDir() const /*override*/;
189:     virtual ::std::vector<::Pack const*> const getKnownSkinPacksInPremiumDir() const /*override*/;
193:     virtual void forEachLoadedSkinPack(::std::function<void(::SkinPack const&)> const& callback) const /*override*/;
195:     virtual ::SkinPack* getSkinPackById(::mce::UUID const& packId) const /*override*/;
197:     virtual ::SkinPack* getSkinPackByIdHash(uint64 packIdHash) const /*override*/;
199:     virtual ::SemVersion const& getVersionOfKnownSkinPack(::mce::UUID const& packId) const /*override*/;
201:     virtual bool isSkinPackKnown(::mce::UUID const& packId) const /*override*/;
203:     virtual bool isSkinPackLoaded(::mce::UUID const& packId) const /*override*/;
205:     virtual bool isKnownSkinPackUnLoaded(::mce::UUID const& packId) const /*override*/;
207:     virtual bool isSkinPackLoading(::mce::UUID const& packId) const /*override*/;
209:     virtual bool isSkinPackOwned(::ContentIdentity const& contentIdentity) const /*override*/;
211:     virtual ::Skin const* getSkinBySerializableName(::std::string const& serializableName) const /*override*/;
213:     virtual ::Skin const* getSkin(::SkinHandle const& skinHandle) const /*override*/;
215:     virtual bool canUseSkin(::Skin const* skin) const /*override*/;
217:     virtual bool canUseSkin(::SkinHandle const& skinHandle) const /*override*/;
222:     virtual ::SkinHandle addCustomSkin(::SkinHandle const& customSkinHandle) /*override*/;
224:     virtual ::SkinHandle
227:     virtual ::SkinHandle addCustomSkin(
232:     virtual bool canPickSkin() const /*override*/;
234:     virtual void pickSkin(::std::function<void(bool, ::std::string)> onPickSkin) /*override*/;
236:     virtual void reloadSkinPackLocText() /*override*/;
238:     virtual ::Bedrock::NotNullNonOwnerPtr<::IContentKeyProvider const> getSkinKeyProvider() const /*override*/;
240:     virtual bool isValidSkin(::ResourceLocation const& skinLocation) const /*override*/;
242:     virtual void loadSkin(::ResourceLocation const& skinLocation) /*override*/;
244:     virtual void unloadSkin(::ResourceLocation const& skinLocation) /*override*/;
246:     virtual bool loadCustomSkinTexture(::ResourceLocation const& skinLocation) /*override*/;
252:     virtual uint64 getLoadedSkinPackCount() const /*override*/;
254:     virtual uint64 getLoadingSkinPackCount() const /*override*/;
256:     virtual uint64 getUnloadedSkinPackCount() const /*override*/;
258:     virtual void deleteUnreferencedCustomSkinFiles(::std::vector<::SkinHandle> const& referencedSkins) /*override*/;
268:     MCNAPI SkinRepository(
278:     MCNAPI bool _loadSkinPack(::gsl::not_null<::std::shared_ptr<::Pack>> pack, bool);
280:     MCNAPI void _touchSkinPack(::mce::UUID const& packId, ::SkinRepository::SkinPackEntry const& entry) const;
282:     MCNAPI bool
285:     MCNAPI void _unloadAndDeleteSkinPack(::mce::UUID const& packId, ::SkinRepository::EntryDisposition disposition);
287:     MCNAPI ::SkinPackPin pinSkinPack(::mce::UUID const& packId);
293:     MCNAPI void* $ctor(
307:     MCNAPI void $flushResourceLoaderTasks();
309:     MCNAPI ::Core::PathBuffer<::std::string> $getCustomSkinDirectoryPath() const;
311:     MCNAPI ::std::optional<::Core::PathBuffer<::std::string>> $getSharedCustomSkinDirectoryPath() const;
313:     MCNAPI void $update(::ResourcePackManager& resourcePackManager);
315:     MCNAPI void
318:     MCNAPI bool $importSkinPack(::gsl::not_null<::std::shared_ptr<::Pack>> pack, bool isTitleLocked);
320:     MCNAPI bool
323:     MCNAPI bool $tryLoadSkinPack(::mce::UUID const& packId, bool shouldNotifyPlayer);
325:     MCNAPI bool $loadSkinPack(::mce::UUID const& packId);
327:     MCNAPI void $loadSkinPackAsync(::mce::UUID const& packId, ::SkinPackMeta const& metadata);
329:     MCNAPI void $unloadAndDeleteSkinPack(::mce::UUID const& packId);
331:     MCNAPI void $unloadAndDeleteSkinPackForReimport(::mce::UUID const& packId);
333:     MCNAPI void $cancelPendingLoads();
335:     MCNAPI ::std::vector<::Pack const*> const $getKnownSkinPacks() const;
337:     MCNAPI ::std::vector<::Pack const*> const $getKnownSkinPacksInPackage() const;
339:     MCNAPI ::std::vector<::Pack const*> const $getKnownSkinPacksInUserDir() const;
341:     MCNAPI ::std::vector<::Pack const*> const $getKnownSkinPacksInPremiumDir() const;
343:     MCNAPI void $forEachPack(::std::function<void(::Pack const&)> const& callback) const;
345:     MCNAPI void $forEachLoadedSkinPack(::std::function<void(::SkinPack const&)> const& callback) const;
347:     MCNAPI ::SkinPack* $getSkinPackById(::mce::UUID const& packId) const;
349:     MCNAPI ::SkinPack* $getSkinPackByIdHash(uint64 packIdHash) const;
351:     MCNAPI ::SemVersion const& $getVersionOfKnownSkinPack(::mce::UUID const& packId) const;
353:     MCNAPI bool $isSkinPackKnown(::mce::UUID const& packId) const;
355:     MCNAPI bool $isSkinPackLoaded(::mce::UUID const& packId) const;
357:     MCNAPI bool $isKnownSkinPackUnLoaded(::mce::UUID const& packId) const;
359:     MCNAPI bool $isSkinPackLoading(::mce::UUID const& packId) const;
361:     MCNAPI bool $isSkinPackOwned(::ContentIdentity const& contentIdentity) const;
363:     MCNAPI ::Skin const* $getSkinBySerializableName(::std::string const& serializableName) const;
365:     MCNAPI ::Skin const* $getSkin(::SkinHandle const& skinHandle) const;
367:     MCNAPI bool $canUseSkin(::Skin const* skin) const;
369:     MCNAPI bool $canUseSkin(::SkinHandle const& skinHandle) const;
371:     MCNAPI ::Core::PathBuffer<::Core::BasicStackString<char, 1024>>
374:     MCNAPI ::SkinHandle $addCustomSkin(::SkinHandle const& customSkinHandle);
376:     MCNAPI ::SkinHandle
379:     MCNAPI ::SkinHandle
382:     MCNAPI bool $canPickSkin() const;
384:     MCNAPI void $pickSkin(::std::function<void(bool, ::std::string)> onPickSkin);
386:     MCNAPI void $reloadSkinPackLocText();
388:     MCNAPI ::Bedrock::NotNullNonOwnerPtr<::IContentKeyProvider const> $getSkinKeyProvider() const;
390:     MCNAPI bool $isValidSkin(::ResourceLocation const& skinLocation) const;
392:     MCNAPI void $loadSkin(::ResourceLocation const& skinLocation);
394:     MCNAPI void $unloadSkin(::ResourceLocation const& skinLocation);
396:     MCNAPI bool $loadCustomSkinTexture(::ResourceLocation const& skinLocation);
398:     MCNAPI void $beginAsyncInit(::TaskGroup& taskGroup);
400:     MCNAPI bool $isInitialized() const;
402:     MCNAPI uint64 $getLoadedSkinPackCount() const;
404:     MCNAPI uint64 $getLoadingSkinPackCount() const;
406:     MCNAPI uint64 $getUnloadedSkinPackCount() const;
408:     MCNAPI void $deleteUnreferencedCustomSkinFiles(::std::vector<::SkinHandle> const& referencedSkins);
410:     MCNAPI void $onImagePickingSuccess(::std::string const& temporaryFilePath);
412:     MCNAPI void $onImagePickingCanceled();
```

## mc/client/player/LocalPlayer.h

SHA256: `c95789a56cf31037f8ea16873339cba45ffeade378cdd4f5f1060c1110a11e20`

```cpp
117:         ::ll::TypedStorage<8, 8, int64> mEmoteButtonDownStartTime;
118:         ::ll::TypedStorage<1, 1, bool>  mIsExpediateSelectionActive;
135:         ::ll::TypedStorage<1, 1, ::LocalPlayer::FellFromWorldHeightAchievementTracker::FallState> mState;
136:         ::ll::TypedStorage<4, 4, int>                                                             mCheckAliveTicks;
137:         ::ll::TypedStorage<1, 1, bool>                                                            mHasSentAchievement;
145:         ::ll::TypedStorage<1, 1, bool>         mIsUndergroundCurrentTick;
146:         ::ll::TypedStorage<1, 1, bool>         mWasUndergroundPreviousTick;
147:         ::ll::TypedStorage<1, 1, bool>         mForceInitialEventingPropertyUpdate;
148:         ::ll::TypedStorage<4, 12, ::BlockPos>  mPreviousBlockPos;
149:         ::ll::TypedStorage<1, 1, ::Brightness> mPreviousNaturalLightLevel;
157:         ::ll::TypedStorage<1, 1, ::SharedTypes::Legacy::ContainerType> mContainerTypeToClose;
158:         ::ll::TypedStorage<1, 1, bool>                                 mShouldCloseContainerScreen;
165:     ::ll::TypedStorage<8, 112, ::InventoryMenu>                             mInventoryMenu;
166:     ::ll::TypedStorage<4, 4, float>                                         mPortalEffectTime;
167:     ::ll::TypedStorage<4, 4, float>                                         mOPortalEffectTime;
168:     ::ll::TypedStorage<8, 16, ::LocalPlayer::EmoteExpediateData>            mEmoteExpediateData;
169:     ::ll::TypedStorage<4, 20, ::LocalPlayer::UndergroundTelemetryHeuristic> mUndergroundTelemetryHeuristic;
170:     ::ll::TypedStorage<4, 12, ::LocalPlayer::FellFromWorldHeightAchievementTracker>
172:     ::ll::TypedStorage<8, 16, ::Bedrock::PubSub::Subscription>               mLowMemorySubscription;
173:     ::ll::TypedStorage<8, 8, ::IClientInstance&>                             mClient;
174:     ::ll::TypedStorage<4, 4, int>                                            mCanCloseScreenOnHurtAfterTime;
175:     ::ll::TypedStorage<4, 12, ::Vec3>                                        mlastFrameDelta;
176:     ::ll::TypedStorage<1, 1, bool>                                           mEnablePortalEffect;
177:     ::ll::TypedStorage<8, 152, ::ItemStack>                                  mSentOffhandItem;
178:     ::ll::TypedStorage<8, 152, ::ItemStack>                                  mSentInventoryItem;
179:     ::ll::TypedStorage<4, 4, int>                                            mSentSelectedSlot;
180:     ::ll::TypedStorage<1, 2, ::LocalPlayer::ContainerCloseInfo>              mContainerCloseInfo;
181:     ::ll::TypedStorage<8, 72, ::ClientLocatorBar>                            mClientLocatorBar;
182:     ::ll::TypedStorage<8, 8, uint64>                                         mSessionTickCount;
183:     ::ll::TypedStorage<8, 24, ::std::vector<::LocalPlayer::RegionListener*>> mRegionListeners;
184:     ::ll::TypedStorage<1, 1, bool>                                           mDamagedByMobThisFrame;
185:     ::ll::TypedStorage<1, 1, bool>                                           mIsTeacher;
186:     ::ll::TypedStorage<1, 1, bool>                                           mIsExternalCommunicationAllowed;
187:     ::ll::TypedStorage<1, 1, bool>                                           mHasBeenInitialized;
188:     ::ll::TypedStorage<1, 1, bool>                                           mPrevTransitionBlocking;
189:     ::ll::TypedStorage<8, 32, ::std::string>                                 mInventorySearchString;
190:     ::ll::TypedStorage<8, 32, ::std::string>                                 mFurnaceSearchString;
191:     ::ll::TypedStorage<8, 32, ::std::string>                                 mBlastFurnaceSearchString;
192:     ::ll::TypedStorage<8, 32, ::std::string>                                 mSmokerSearchString;
193:     ::ll::TypedStorage<8, 64, ::std::unordered_set<::mce::UUID>>             mAllSentEmotePieceIds;
194:     ::ll::TypedStorage<8, 48, ::HashedString>                                mCurrentStructureFeature;
195:     ::ll::TypedStorage<8, 152, ::ItemStack>                                  mItemActivationItem;
196:     ::ll::TypedStorage<4, 4, int>                                            mItemActivationTicks;
197:     ::ll::TypedStorage<4, 4, float>                                          mItemActivationOffsetX;
198:     ::ll::TypedStorage<4, 4, float>                                          mItemActivationOffsetY;
199:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::PlayerAutomationObserver>>  mAutomationObserver;
200:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::SubChunkRequestSubscriber>> mSubChunkSubscriber;
201:     ::ll::TypedStorage<4, 4, uint>                                           mTickingAreaChunkIndexToCheckForRequests;
202:     ::ll::TypedStorage<8, 32, ::NetworkChunkSubscriber>                      mChunkSubscriberView;
203:     ::ll::TypedStorage<1, 1, ::PlayerRespawnState>                           mClientRespawnState;
204:     ::ll::TypedStorage<4, 12, ::Vec3>                                        mClientRespawnPotentialPosition;
205:     ::ll::TypedStorage<4, 4, int>                                            mRenderChunkRadiusLowMemoryWatermark;
206:     ::ll::TypedStorage<8, 32, ::std::string>                                 mLastDeathInfo;
207:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::Editor::IEditorPlayer>>     mEditorClientPlayer;
208:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::Bedrock::DDUI::DataStoreSyncClient>> mDataStoreSync;
209:     ::ll::TypedStorage<4, 4, float>                                                   mCurrentExpCache;
210:     ::ll::TypedStorage<4, 4, int>                                                     mCurrentLevelCache;
211:     ::ll::TypedStorage<8, 8, ::std::chrono::steady_clock::time_point>                 mLastLevelChangedTimePoint;
212:     ::ll::TypedStorage<8, 8, ::std::chrono::steady_clock::time_point>                 mLastXPContainerClosedTimePoint;
213:     ::ll::TypedStorage<1, 1, bool>                                                    mPreparedMainChunkSource;
214:     ::ll::TypedStorage<8, 16, ::Bedrock::PubSub::Subscription> mVisibleTouchJoystickLockSubscription;
215:     ::ll::TypedStorage<8, 48, ::Bedrock::PubSub::Publisher<void(), ::Bedrock::PubSub::ThreadModel::SingleThreaded, 0>>
217:     ::ll::TypedStorage<8, 48, ::Bedrock::PubSub::Publisher<void(), ::Bedrock::PubSub::ThreadModel::SingleThreaded, 0>>
219:     ::ll::TypedStorage<8, 48, ::Bedrock::PubSub::Publisher<void(), ::Bedrock::PubSub::ThreadModel::SingleThreaded, 0>>
420:     MCNAPI LocalPlayer(
435:     MCAPI void _applyTurnDelta(::Vec2 const& turnOffset);
437:     MCNAPI void _forceCameraCut();
439:     MCNAPI ::CrashDumpLogStringID _getCrashDumpLogCategory();
441:     MCNAPI void _logCDEvent(
448:     MCNAPI void _prepareMainChunkSource(::ChunkPos const& center);
450:     MCNAPI float checkSecondsSinceLevelChanged();
452:     MCNAPI void closeNpcInteractScreen(::ActorUniqueID const& npcId);
454:     MCNAPI void createEditorPlayer(::Bedrock::NonOwnerPointer<::Editor::IEditorManager> editorManager);
456:     MCNAPI void describeBlock();
458:     MCNAPI float getFieldOfViewModifier() const;
460:     MCAPI float getPickRange() const;
462:     MCNAPI void handleArmorDamage(::ArmorSlotAndDamagePair const& armorSlotAndDamage);
464:     MCNAPI void hurtTo(int newHealth);
466:     MCAPI void localPlayerTurn(::Vec2 const& deltaRot);
468:     MCAPI void missedSwing();
470:     MCNAPI void openCodeScreen(::OpenCodeMethod openMethod);
472:     MCAPI void pickBlock(::HitResult const& hitResult, bool withData);
474:     MCNAPI void playEmoteSlot(int slotIndex, bool playChatMessage);
476:     MCNAPI void pushChangeDimensionLoadingScreen(::DimensionType toId);
478:     MCNAPI void requestChunkRadius(uint chunkRadius);
480:     MCNAPI void sendInput();
482:     MCNAPI void setAllEmotePlayedTelemetryData(::std::string const& emoteProductId, int emoteSlotNumber);
484:     MCNAPI void setCurrentStructureFeature(::HashedString structureFeature);
486:     MCNAPI void startPaddling(::SharedTypes::Side side);
488:     MCNAPI void stopPaddling(::SharedTypes::Side side);
494:     MCNAPI static void _populateLegacyTransactionRequest(
500:     MCNAPI static ::LocalPlayer* tryGetFromEntity(::EntityContext& entity, bool includeRemoved);
506:     MCNAPI void* $ctor(
525:     MCNAPI void $reloadHardcodedClient(::ActorInitializationMethod method);
527:     MCNAPI void $prepareRegion(::ChunkSource& mainChunkSource);
529:     MCNAPI void $suspendRegion();
531:     MCNAPI void $destroyRegion();
533:     MCAPI void $tickWorld(::Tick const& currentTick);
535:     MCNAPI void $frameUpdate(::FrameUpdateContextBase& frameUpdateContextBase);
537:     MCNAPI ::std::vector<::ChunkPos> const& $getTickingOffsets() const;
539:     MCAPI void $normalTick();
541:     MCNAPI bool $startRiding(::Actor& vehicle, bool forceRiding);
543:     MCNAPI void $aiStep();
545:     MCNAPI void $addAdditionalSaveData(::CompoundTag& entityTag) const;
547:     MCNAPI void $readAdditionalSaveData(::CompoundTag const& tag, ::DataLoadHelper& dataLoadHelper);
549:     MCNAPI void $deleteContainerManager();
551:     MCNAPI void $openPortfolio();
553:     MCNAPI void $openBook(int bookSlot, bool editable, int page, ::BlockActor* lectern);
555:     MCNAPI void $openChalkboard(::ChalkboardBlockActor& chalkboard, bool showLockToggle);
557:     MCNAPI void $openNpcInteractScreen(::std::shared_ptr<::INpcDialogueData> data);
559:     MCNAPI void $openTrading(::ActorUniqueID const& uniqueID, bool useNewScreen);
561:     MCNAPI void $openInventory();
563:     MCNAPI void $setContainerData(::IContainerManager& menu, int id, int value);
565:     MCNAPI void $slotChanged(
574:     MCNAPI void $refreshContainer(::IContainerManager& menu);
576:     MCNAPI bool $isLoading() const;
578:     MCNAPI void $stopLoading();
580:     MCNAPI void $respawn();
582:     MCNAPI void
585:     MCNAPI void $displayTextObjectMessage(
591:     MCNAPI void $displayWhisperMessage(
599:     MCNAPI ::BedSleepingResult $startSleepInBed(::BlockPos const& pos, bool setsRespawn, float sleepOffset);
601:     MCNAPI void $stopSleepInBed(bool forcefulWakeUp, bool updateLevelList);
603:     MCNAPI bool $canStartSleepInBed();
605:     MCNAPI void $handleInsidePortal(::BlockPos const& portalPos);
607:     MCAPI bool $swing(::ActorSwingSource swingSource, ::HandSlot handSlot);
609:     MCAPI void $setSneaking(bool _isSneaking);
611:     MCAPI void $setSprinting(bool _isSprinting);
613:     MCNAPI void $playEmote(::std::string const& pieceId, bool const playChatMessage);
615:     MCNAPI void $resetRot();
617:     MCNAPI void $resetUserPos(::ActorResetRule resetRule);
619:     MCNAPI void
622:     MCNAPI void $changeDimension(::DimensionType toId);
624:     MCNAPI void $changeDimension(::ChangeDimensionPacket const& packet);
626:     MCNAPI void $setPlayerGameType(::GameType gameType);
628:     MCNAPI ::ActorUniqueID $getControllingPlayer() const;
630:     MCAPI void $_fireDimensionChanged();
632:     MCAPI bool $isAutoJumpEnabled() const;
634:     MCNAPI bool $setItemSlot(::SharedTypes::Legacy::EquipmentSlot slot, ::ItemStack const& item);
636:     MCNAPI void $setOffhandSlot(::ItemStack const& item);
638:     MCNAPI void $setArmor(::SharedTypes::Legacy::ArmorSlot slot, ::ItemStack const& item);
640:     MCNAPI ::IMinecraftEventing* $getEventing() const;
642:     MCNAPI uint $getUserId() const;
644:     MCNAPI bool $isInTrialMode();
646:     MCNAPI void $setAbilities(::LayeredAbilities const& newAbilities);
648:     MCNAPI void $die(::ActorDamageSource const& source);
650:     MCNAPI void $onEffectRemoved(::MobEffectInstance& effect);
652:     MCNAPI void $addExperience(int xp);
654:     MCNAPI void $addLevels(int levels);
656:     MCNAPI bool $isActorRelevant(::Actor const& actor);
658:     MCAPI void $handleEntityEvent(::ActorEvent id, int data);
660:     MCNAPI void $checkMovementStats(::Vec3 const& d);
662:     MCNAPI ::HashedString $getCurrentStructureFeature() const;
664:     MCNAPI bool $isTeacher() const;
666:     MCNAPI bool $isExternalCommunicationAllowed() const;
668:     MCNAPI void $sendInventoryTransaction(::InventoryTransaction const& transaction) const;
670:     MCAPI void $sendComplexInventoryTransaction(::std::unique_ptr<::ComplexInventoryTransaction> transaction) const;
672:     MCNAPI void $sendNetworkPacket(::Packet& packet) const;
674:     MCNAPI ::PlayerEventCoordinator& $getPlayerEventCoordinator();
676:     MCNAPI void $applySnapshot(
681:     MCNAPI void $destroyEditorPlayer();
683:     MCNAPI ::Bedrock::NonOwnerPointer<::Editor::IEditorPlayer> $getEditorPlayer() const;
685:     MCNAPI void $requestMissingSubChunk(::SubChunkPos const& scp);
687:     MCNAPI uchar $getMaxChunkBuildRadius() const;
689:     MCNAPI void $setBehaviorCommandStatus(::std::string const& name, ::BehaviorStatus status);
691:     MCNAPI ::std::unique_ptr<::ISparseContainerSetListener> $createSparseContainerListener();
693:     MCNAPI void $emitCriticalHitParticles(::Actor const& target, int particleCount);
695:     MCNAPI ::ActorHurtResult
```

## mc/client/renderer/actor/ActorRenderData.h

SHA256: `0a1fb8978b629cfa01fde86a8f097ff511a6b4ac2fbb8ba8c8e93337d18cf6ec`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/math/Vec2.h"
7: #include "mc/deps/core/math/Vec3.h"
8: #include "mc/deps/minecraft_renderer/framebuilder/CustomSurfaceShaderMetadata.h"
9:
10: // auto generated forward declare list
11: // clang-format off
12: class Actor;
13: class AnimationComponent;
14: class BaseActorRenderContext;
15: class ItemStack;
16: class Mob;
17: class MolangVariableMap;
18: class Vec4;
19: namespace mce { class Color; }
20: // clang-format on
21:
22: class ActorRenderData {
23: public:
24:     // member variables
25:     // NOLINTBEGIN
26:     ::ll::TypedStorage<8, 8, ::Actor*>                                         mActor;
27:     ::ll::TypedStorage<8, 8, ::ItemStack const*>                               mItemStack;
28:     ::ll::TypedStorage<4, 12, ::Vec3>                                          position;
29:     ::ll::TypedStorage<4, 8, ::Vec2>                                           rotation;
30:     ::ll::TypedStorage<4, 8, ::Vec2>                                           mHeadRot;
31:     ::ll::TypedStorage<1, 1, bool>                                             glint;
32:     ::ll::TypedStorage<1, 1, bool>                                             mIgnoreLighting;
33:     ::ll::TypedStorage<1, 1, bool>                                             mIsInUI;
34:     ::ll::TypedStorage<4, 4, float>                                            mDeltaTime;
35:     ::ll::TypedStorage<8, 8, ::AnimationComponent&>                            mAnimationComponent;
36:     ::ll::TypedStorage<8, 8, ::MolangVariableMap&>                             mVariables;
37:     ::ll::TypedStorage<4, 8, ::mce::framebuilder::CustomSurfaceShaderMetadata> mCSSMetadata;
38:     // NOLINTEND
39:
40: public:
41:     // prevent constructor by default
42:     ActorRenderData& operator=(ActorRenderData const&);
43:     ActorRenderData(ActorRenderData const&);
44:     ActorRenderData();
45:
46: public:
47:     // member functions
48:     // NOLINTBEGIN
49:     MCNAPI void _Level_setupShading(
50:         ::BaseActorRenderContext& renderContext,
51:         ::mce::Color const&       overlayColor,
52:         ::mce::Color const&       changeColor,
53:         ::mce::Color const&       changeColor2,
54:         ::Vec4 const&             uvAnim,
55:         float                     br,
56:         bool                      ignoreLighting,
57:         bool                      filterLighting,
58:         bool                      isEnchanted
59:     ) const;
60:
61:     MCNAPI void _UI_setupShading(
62:         ::BaseActorRenderContext& renderContext,
63:         ::mce::Color const&,
64:         ::mce::Color const&,
65:         ::mce::Color const&,
66:         ::Vec4 const& uvAnim,
67:         float,
68:         bool,
69:         bool
70:     ) const;
71:     // NOLINTEND
72:
73: public:
74:     // static functions
75:     // NOLINTBEGIN
76:     MCAPI static ::std::optional<::std::pair<float, float>>
77:     getDamageOrGlidingXYRotation(::Mob const& mob, float actorFrameAlpha, bool isFirstPersonPlayer);
78:
79:     MCNAPI static ::std::optional<::std::pair<float, float>> getNamedRotationAndOffset(::Mob const& mob);
80:     // NOLINTEND
81: };
```

## mc/client/renderer/FrameUpdateContext.h

SHA256: `b0470f118b8a7134abd03c8e4c19bab6e1824db2b2068047ae73e0edbb9b1255`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/client/renderer/FrameUpdateContextBase.h"
7:
8: // auto generated forward declare list
9: // clang-format off
10: class MinecraftGameplayGraphicsResources;
11: class Tessellator;
12: namespace mce { class RenderContext; }
13: namespace mce { class TextureGroup; }
14: // clang-format on
15:
16: class FrameUpdateContext : public ::FrameUpdateContextBase {
17: public:
18:     // member variables
19:     // NOLINTBEGIN
20:     ::ll::TypedStorage<8, 8, ::mce::RenderContext&>                   mRenderContext;
21:     ::ll::TypedStorage<8, 8, ::MinecraftGameplayGraphicsResources&>   mMinecraftGameplayGraphicsResources;
22:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::mce::TextureGroup>> mTextureGroup;
23:     ::ll::TypedStorage<8, 8, ::Tessellator&>                          mTessellator;
24:     // NOLINTEND
25:
26: public:
27:     // prevent constructor by default
28:     FrameUpdateContext& operator=(FrameUpdateContext const&);
29:     FrameUpdateContext(FrameUpdateContext const&);
30:     FrameUpdateContext();
31:
32: public:
33:     // member functions
34:     // NOLINTBEGIN
35:     MCNAPI ~FrameUpdateContext();
36:     // NOLINTEND
37:
38: public:
39:     // destructor thunk
40:     // NOLINTBEGIN
41:     MCNAPI void $dtor();
42:     // NOLINTEND
43: };
```

## mc/client/renderer/FrameUpdateContextBase.h

SHA256: `ee9db7f69fe7375f6089fffda142105acf1b854dd1d14571d2ea0e45347eae9c`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: class FrameUpdateContextBase {};
```

## mc/client/renderer/TextureGroup.h

SHA256: `2e78567178b88e18b6ee621c8c4b85819e597a0e0a090ac4b50dc883a64657b7`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/client/model/models/AsyncCachedTextureLoader.h"
7: #include "mc/client/renderer/ImageBufferResourceManager.h"
8: #include "mc/client/renderer/ImageCacheMode.h"
9: #include "mc/client/renderer/TextureLoadMode.h"
10: #include "mc/deps/core/resource/ResourceLocation.h"
11: #include "mc/deps/core/threading/Async.h"
12: #include "mc/deps/core/threading/CountTracker.h"
13: #include "mc/deps/core/threading/SharedAsync.h"
14: #include "mc/deps/core/utility/EnableNonOwnerReferences.h"
15: #include "mc/deps/core/utility/NonOwnerPointer.h"
16: #include "mc/deps/core_graphics/ImageBuffer.h"
17: #include "mc/deps/core_graphics/TextureSetLayerType.h"
18: #include "mc/deps/minecraft_renderer/renderer/TextureGroupBase.h"
19: #include "mc/resources/ResourceLoadType.h"
20: #include "mc/util/texture_set_helpers/TextureSetDefinitionLoader.h"
21:
22: // auto generated forward declare list
23: // clang-format off
24: class BedrockTexture;
25: class IAdvancedGraphicsOptions;
26: class ResourceLoadManager;
27: class ResourceLocationPair;
28: namespace cg { class TextureSetDefinition; }
29: namespace mce { class ImageResourceLoader; }
30: namespace mce { class LRUCache; }
31: namespace mce { class TextureContainer; }
32: namespace mce { class TexturePtr; }
33: namespace mce { struct TextureResourceService; }
34: // clang-format on
35:
36: namespace mce {
37:
38: class TextureGroup : public ::Bedrock::EnableNonOwnerReferences, public ::mce::TextureGroupBase {
39: public:
40:     // TextureGroup inner types define
41:     using LoadResult = ::Bedrock::Threading::Async<void>;
42:
43:     using TextureMap = ::std::map<::ResourceLocation, ::BedrockTexture>;
44:
45:     using TextureLoadKey = ::std::pair<::ResourceLocation, ::TextureLoadMode>;
46:
47: public:
48:     // member variables
49:     // NOLINTBEGIN
50:     ::ll::TypedStorage<8, 24, ::Bedrock::NotNullNonOwnerPtr<::IAdvancedGraphicsOptions>> mAdvancedGraphicsOptions;
51:     ::ll::TypedStorage<8, 352, ::AsyncCachedTextureLoader>                               mAsyncTextureLoader;
52:     ::ll::TypedStorage<8, 16, ::std::map<::ResourceLocation, ::BedrockTexture>>          mLoadedTextures;
53:     ::ll::TypedStorage<8, 24, ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager>>      mResourceLoadManager;
54:     ::ll::TypedStorage<8, 8, ::mce::TextureResourceService&>                             mResourceService;
55:     ::ll::TypedStorage<8, 48, ::cg::ImageBuffer const>                                   mMissingTexture;
56:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::mce::ImageResourceLoader>>             mImageResourceLoader;
57:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::TextureSetHelpers::TextureSetDefinitionLoader::ResourceHelper>>
58:                                                                                      mTextureSetResourceHelper;
59:     ::ll::TypedStorage<8, 16, ::std::map<::ResourceLocation, ::std::optional<uint>>> mTouchedTextures;
60:     ::ll::TypedStorage<8, 16, ::ImageBufferResourceManager>                          mImageBufferCache;
61:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::mce::LRUCache>>                     mLRUCache;
62:     ::ll::TypedStorage<
63:         8,
64:         16,
65:         ::std::map<::std::pair<::ResourceLocation, ::TextureLoadMode>, ::Bedrock::Threading::SharedAsync<void>>>
66:                                                                   mLoadQueueResults;
67:     ::ll::TypedStorage<8, 16, ::Bedrock::Threading::Async<void>>  mQueueLoadResultCoroutine;
68:     ::ll::TypedStorage<8, 16, ::Bedrock::Threading::CountTracker> mPendingLoadTaskCounter;
69:     ::ll::TypedStorage<8, 8, ::std::atomic<uint64>>               mOutstandingTaskMemory;
70:     ::ll::TypedStorage<8, 8, ::std::atomic<uint64>>               mOutstandingTaskCount;
71:     // NOLINTEND
72:
73: public:
74:     // prevent constructor by default
75:     TextureGroup& operator=(TextureGroup const&);
76:     TextureGroup(TextureGroup const&);
77:     TextureGroup();
78:
79: public:
80:     // virtual functions
81:     // NOLINTBEGIN
82:     virtual ~TextureGroup() /*override*/;
83:
84:     virtual ::mce::TexturePtr getTexture(
85:         ::ResourceLocation const&       resourceLocation,
86:         bool const                      forceReload,
87:         ::std::optional<uint>           optLoadOrder,
88:         ::cg::TextureSetLayerType const textureType
89:     ) /*override*/;
90:     // NOLINTEND
91:
92: public:
93:     // member functions
94:     // NOLINTBEGIN
95:     MCNAPI TextureGroup(
96:         ::Bedrock::NotNullNonOwnerPtr<::IAdvancedGraphicsOptions> advancedGraphicsOptions,
97:         ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager>      resourceLoadManager,
98:         ::mce::TextureResourceService&                            textureResourceService
99:     );
100:
101:     MCNAPI TextureGroup(
102:         ::Bedrock::NotNullNonOwnerPtr<::IAdvancedGraphicsOptions> advancedGraphicsOptions,
103:         ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager>      resourceLoadManager,
104:         ::mce::TextureResourceService&                            textureResourceService,
105:         ::std::shared_ptr<::mce::ImageResourceLoader>             imageResourceLoader
106:     );
107:
108:     MCNAPI void _loadTextureAsyncUrgentlyIfTouched(
109:         ::std::pair<::ResourceLocation, ::TextureLoadMode> const& textureLoadKey,
110:         ::std::optional<::ResourceLoadType> const                 optionalLoadType
111:     );
112:
113:     MCNAPI void _loadTexturesAsync(
114:         ::gsl::span<::ResourceLocationPair> const locationPairs,
115:         ::std::optional<::ResourceLoadType> const resourceLoadType
116:     );
117:
118:     MCNAPI void addEmptyTexture(::ResourceLocation const& resourceLocation, int width, int height);
119:
120:     MCNAPI void enableLRUCache(uint64 cacheSize);
121:
122:     MCNAPI uint64 estimateMemoryUsage() const;
123:
124:     MCNAPI ::cg::ImageBuffer* getCachedImageOrLoadAsync(::ResourceLocation const& imageToLoad);
125:
126:     MCAPI ::cg::ImageBuffer* getCachedImageOrLoadSync(::ResourceLocation const& resourceLocation, bool forceReload);
127:
128:     MCNAPI bool isLoaded(
129:         ::ResourceLocation const& resourceLocation,
130:         bool                      ignoreCreation,
131:         ::cg::TextureSetLayerType textureType
132:     ) const;
133:
134:     MCNAPI ::nonstd::expected<void, ::std::error_condition>
135:     loadImageSyncAndInsertIntoCache(::ResourceLocation const& resourceLocation, bool splitAsArray);
136:
137:     MCNAPI ::Bedrock::Threading::Async<void> loadTextureAsync(
138:         ::ResourceLocation const&           resourceLocation,
139:         ::TextureLoadMode                   textureLoadMode,
140:         ::std::optional<::ResourceLoadType> resourceLoadType,
141:         ::std::optional<uint>               optLoadOrder
142:     );
143:
144:     MCAPI void
145:     loadTexturesAsync(::gsl::span<::ResourceLocation> locations, ::std::optional<::ResourceLoadType> resourceLoadType);
146:
147:     MCNAPI void reloadAllTextures();
148:
149:     MCNAPI void reloadImages(
150:         ::gsl::span<::ResourceLocationPair> imagesToLoadAsync,
151:         ::gsl::span<::ResourceLocation>     imagesToImmediatelyLoad,
152:         ::std::vector<::ResourceLocation>   texturesToKeep,
153:         ::ImageCacheMode
154:     );
155:
156:     MCNAPI void setTextureMetadata(
157:         ::ResourceLocation const&                                      resourceLocation,
158:         ::gsl::not_null<::std::shared_ptr<::cg::TextureSetDefinition>> textureSetDefinition
159:     );
160:
161:     MCNAPI void unloadAllTextures();
162:
163:     MCAPI bool unloadTexture(::ResourceLocation const& resourceLocation, bool assertOnFailure);
164:
165:     MCAPI bool updateTextureInPlace(::ResourceLocation const& resourceLocation, ::cg::ImageBuffer imageBuffer);
166:
167:     MCAPI ::BedrockTexture& uploadTexture(::ResourceLocation const& resourceLocation, ::cg::ImageBuffer imageBuffer);
168:
169:     MCNAPI ::BedrockTexture& uploadTexture(
170:         ::ResourceLocation const&                                      resourceLocation,
171:         ::gsl::not_null<::std::shared_ptr<::cg::TextureSetDefinition>> textureSetDefinition
172:     );
173:
174:     MCAPI ::BedrockTexture& uploadTexture(
175:         ::ResourceLocation const& resourceLocation,
176:         ::mce::TextureContainer&& textureContainer,
177:         ::std::string_view        optionalIdentifier
178:     );
179:     // NOLINTEND
180:
181: public:
182:     // constructor thunks
183:     // NOLINTBEGIN
184:     MCNAPI void* $ctor(
185:         ::Bedrock::NotNullNonOwnerPtr<::IAdvancedGraphicsOptions> advancedGraphicsOptions,
186:         ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager>      resourceLoadManager,
187:         ::mce::TextureResourceService&                            textureResourceService
188:     );
189:
190:     MCNAPI void* $ctor(
191:         ::Bedrock::NotNullNonOwnerPtr<::IAdvancedGraphicsOptions> advancedGraphicsOptions,
192:         ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager>      resourceLoadManager,
193:         ::mce::TextureResourceService&                            textureResourceService,
194:         ::std::shared_ptr<::mce::ImageResourceLoader>             imageResourceLoader
195:     );
196:     // NOLINTEND
197:
198: public:
199:     // destructor thunk
200:     // NOLINTBEGIN
201:     MCNAPI void $dtor();
202:     // NOLINTEND
203:
204: public:
205:     // virtual function thunks
206:     // NOLINTBEGIN
207:     MCNAPI ::mce::TexturePtr $getTexture(
208:         ::ResourceLocation const&       resourceLocation,
209:         bool const                      forceReload,
210:         ::std::optional<uint>           optLoadOrder,
211:         ::cg::TextureSetLayerType const textureType
212:     );
213:     // NOLINTEND
214: };
215:
216: } // namespace mce
```

## mc/client/world/actor/animation/ClientAnimationComponent.h

SHA256: `b7b57ef2c83dfb67cbb8cf09d47bd374024a692e2f6d475e61199d6faeac5374`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/platform/brstd/function_ref.h"
7: #include "mc/world/actor/SkeletalHierarchyIndex.h"
8: #include "mc/world/actor/animation/AnimationComponent.h"
9:
10: // auto generated forward declare list
11: // clang-format off
12: class ActorAnimationPlayer;
13: class ActorRenderData;
14: class ApplyAnimationContext;
15: class BaseActorRenderContext;
16: class BoneOrientation;
17: class DataDrivenGeometry;
18: class DataDrivenModel;
19: class Matrix;
20: class RenderParams;
21: struct RenderControllerToProcess;
22: // clang-format on
23:
24: class ClientAnimationComponent : public ::AnimationComponent {
25: public:
26:     // member variables
27:     // NOLINTBEGIN
28:     ::ll::TypedStorage<8, 24, ::std::vector<::RenderControllerToProcess>> mRenderControllersToProcess;
29:     ::ll::TypedStorage<8, 24, ::std::vector<::SkeletalHierarchyIndex>>    mSkeletalHierarchiesToProcess;
30:     ::ll::TypedStorage<8, 24, ::std::vector<::Matrix>>                    mQueryableBoneOrientations;
31:     ::ll::TypedStorage<8, 8, void const*>                                 mLastModelInitializedWith;
32:     ::ll::TypedStorage<1, 1, bool>                                        mAreRenderControllersConstant;
33:     // NOLINTEND
34:
35: public:
36:     // virtual functions
37:     // NOLINTBEGIN
38:     virtual ~ClientAnimationComponent() /*override*/ = default;
39:
40:     virtual ::ClientAnimationComponent* tryGetClient() /*override*/;
41:
42:     virtual void visitApplyContext(
43:         ::brstd::function_ref<void(::ApplyAnimationContext const&) const, void(::ApplyAnimationContext const&)> visitor
44:     ) const /*override*/;
45:
46:     virtual void updateQueryableGeometryBoneOrientations() /*override*/;
47:
48:     virtual ::gsl::span<::SkeletalHierarchyIndex const> getSkeletalHierarchiesToProcess() const /*override*/;
49:
50:     virtual void setDirty() /*override*/;
51:
52:     virtual void initializeClientAnimationComponent(
53:         ::std::function<void(::ActorAnimationPlayer&)> animationComponentInitFunction
54:     ) /*override*/;
55:
56:     virtual void ensureClientAnimationComponentIsInitialized() /*override*/;
57:
58:     virtual float _getActorRenderDeltaTime(::ActorRenderData const& data) const /*override*/;
59:
60:     virtual ::Matrix const* getQueryableBoneOrientation(uint64 boneNameHash) const /*override*/;
61:     // NOLINTEND
62:
63: public:
64:     // member functions
65:     // NOLINTBEGIN
66:     MCNAPI bool attemptToSetParentBoneMapping(
67:         ::ClientAnimationComponent& parentAnimationComponent,
68:         ::BoneOrientation&          childBoneOrientation
69:     ) const;
70:
71:     MCAPI ::std::vector<::BoneOrientation>& getBoneOrientationsFromGeometry(::DataDrivenGeometry const& sourceGeo);
72:
73:     MCAPI ::RenderParams& prepRenderParamsForActorRendering(
74:         ::ActorRenderData&                   actorRenderData,
75:         ::BaseActorRenderContext*            baseActorRenderContext,
76:         ::std::shared_ptr<::DataDrivenModel> model,
77:         float                                frameAlpha
78:     );
79:
80:     MCAPI void updateRenderControllersToProcess(
81:         ::std::shared_ptr<::DataDrivenModel> itemModel,
82:         ::RenderParams&                      renderParamsToUseForRenderControllerEvalulation
83:     );
84:     // NOLINTEND
85:
86: public:
87:     // virtual function thunks
88:     // NOLINTBEGIN
89:     MCNAPI ::ClientAnimationComponent* $tryGetClient();
90:
91:     MCNAPI void $visitApplyContext(
92:         ::brstd::function_ref<void(::ApplyAnimationContext const&) const, void(::ApplyAnimationContext const&)> visitor
93:     ) const;
94:
95:     MCNAPI void $updateQueryableGeometryBoneOrientations();
96:
97:     MCNAPI ::gsl::span<::SkeletalHierarchyIndex const> $getSkeletalHierarchiesToProcess() const;
98:
99:     MCNAPI void $setDirty();
100:
101:     MCNAPI void
102:     $initializeClientAnimationComponent(::std::function<void(::ActorAnimationPlayer&)> animationComponentInitFunction);
103:
104:     MCNAPI void $ensureClientAnimationComponentIsInitialized();
105:
106:     MCNAPI float $_getActorRenderDeltaTime(::ActorRenderData const& data) const;
107:
108:     MCNAPI ::Matrix const* $getQueryableBoneOrientation(uint64 boneNameHash) const;
109:     // NOLINTEND
110:
111: public:
112:     // vftables
113:     // NOLINTBEGIN
114:     MCNAPI static void** $vftable();
115:     // NOLINTEND
116: };
```

## mc/deps/core/checked_resource_service/ClientResourcePointer.h

SHA256: `df183434d609f91e9e7d6cb4d1828066a96a136c2d770756b4e3a3b866eb6310`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: #include "mc/external/render_dragon/resources/ResourcePointer.h"
6:
7: namespace mce {
8:
9: template <typename T>
10: class ClientResourcePointer : public ResourcePointer<T> {
11: public:
12:     ClientResourcePointer() = default;
13:     explicit ClientResourcePointer(std::shared_ptr<ResourceBlockTemplate<T>> const& block)
14:     : ResourcePointer<T>(block) {} // [inferred]
15: };
16:
17: } // namespace mce
```

## mc/deps/core/image/Image.h

SHA256: `c91954b107a3e40460870f12c7620e8f5fa197523566813131cf8fc436d0aa22`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/container/Blob.h"
7: #include "mc/deps/core/image/ImageFormat.h"
8: #include "mc/deps/core/image/ImageUsage.h"
9: #include "mc/deps/core/math/AlphaUsage.h"
10:
11: namespace mce {
12:
13: struct Image {
14:
15:     using Storage = mce::Blob;
16:
17:     mce::ImageFormat    imageFormat;
18:     uint32              mWidth;
19:     uint32              mHeight;
20:     uint32              mDepth;
21:     mce::ImageUsage     mUsage;
22:     mce::AlphaUsage     mAlphaUsage;
23:     mce::Image::Storage mImageBytes;
24:
25:     LLNDAPI Image();
26:     LLNDAPI Image(uint32 w, uint32 h, mce::ImageFormat format, mce::ImageUsage usage);
27:     LLNDAPI Image(uint32 w, uint32 h, uint32 d, mce::ImageFormat format, mce::ImageUsage usage);
28:     LLNDAPI Image(mce::Image const&);
29:     LLNDAPI Image(mce::Image&&);
30:     LLNDAPI Image(mce::Image::Storage&&);
31:     LLAPI ~Image();
32:
33:     LLAPI mce::Image& operator=(mce::Image const&);
34:     LLAPI mce::Image& operator=(mce::Image&&);
35:     LLAPI void        setRawImage(mce::Image::Storage&& contents);
36:     LLAPI void        setImageDescription(uint32 w, uint32 h, mce::ImageFormat format, mce::ImageUsage usage);
37:     LLAPI void        setImageDescription(uint32 w, uint32 h, uint32 d, mce::ImageFormat format, mce::ImageUsage usage);
38:     LLAPI void        copyRawImage(mce::Image::Storage const&);
39:     LLAPI mce::Image clone() const;
40:     LLAPI bool       isEmpty() const;
41:     LLAPI void       resizeImageBytesToFitImageDescription();
42: };
43:
44: } // namespace mce
```

## mc/deps/minecraft_renderer/renderer/BedrockTexture.h

SHA256: `fe16a3575bf3ac9925dc871277ef84d0d5d01b71f9be29ca7b4988b925f0db2e`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core_graphics/TextureSetLayerType.h"
7: #include "mc/deps/minecraft_renderer/renderer/IsMissingTexture.h"
8:
9: // auto generated forward declare list
10: // clang-format off
11: class ResourceLocationPair;
12: struct BedrockTextureData;
13: namespace cg { class TextureSetDefinition; }
14: namespace cg { class TextureSetImageContainer; }
15: namespace cg { class TextureSetImageDescription; }
16: namespace mce { class TextureContainer; }
17: namespace mce { struct TextureDescription; }
18: namespace mce { struct TextureResourceService; }
19: // clang-format on
20:
21: class BedrockTexture {
22: public:
23:     // member variables
24:     // NOLINTBEGIN
25:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::BedrockTextureData>> mBedrockTextureData;
26:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::BedrockTextureData>> mBedrockMERSTextureData;
27:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::BedrockTextureData>> mBedrockNormalTextureData;
28:     // NOLINTEND
29:
30: public:
31:     // prevent constructor by default
32:     BedrockTexture(BedrockTexture const&);
33:
34: public:
35:     // member functions
36:     // NOLINTBEGIN
37:     MCNAPI BedrockTexture();
38:
39:     MCNAPI ::std::optional<::ResourceLocationPair> const _getLayerLocation(
40:         ::gsl::not_null<::std::shared_ptr<::cg::TextureSetDefinition>> const textureSetDefinition,
41:         ::cg::TextureSetLayerType                                            layerType
42:     );
43:
44:     MCNAPI bool _loadFromImageBuffer(
45:         ::cg::TextureSetImageContainer&         imageContainer,
46:         ::cg::TextureSetLayerType const         textureType,
47:         ::mce::TextureResourceService&          textureResourceService,
48:         ::cg::TextureSetImageDescription const& setDescription,
49:         ::IsMissingTexture                      isMissing,
50:         ::std::string_view                      debugName
51:     ) const;
52:
53:     MCAPI ::cg::TextureSetImageDescription getTextureSetImageDescription() const;
54:
55:     MCNAPI bool load(
56:         ::mce::TextureResourceService&                                 textureResourceService,
57:         ::gsl::not_null<::std::shared_ptr<::cg::TextureSetDefinition>> textureSetDefinition,
58:         ::std::string_view                                             debugName
59:     );
60:
61:     MCNAPI bool load(
62:         ::mce::TextureResourceService& textureResourceService,
63:         ::mce::TextureContainer&&      textureContainer,
64:         ::IsMissingTexture             isMissingTexture,
65:         ::std::string_view             debugName,
66:         ::cg::TextureSetLayerType      textureType
67:     );
68:
69:     MCNAPI void loadMetadata(::gsl::not_null<::std::shared_ptr<::cg::TextureSetDefinition>> textureSetDefinition);
70:
71:     MCNAPI void loadMetadata(
72:         ::mce::TextureDescription const&    textureDescription,
73:         ::std::optional<::IsMissingTexture> optIsMissingTexture
74:     );
75:
76:     MCNAPI void loadMetadata(
77:         ::cg::TextureSetImageDescription const& textureSetImageDescription,
78:         ::std::optional<::IsMissingTexture>     optIsMissingTexture
79:     );
80:
81:     MCNAPI ::BedrockTexture& operator=(::BedrockTexture const& rhs);
82:
83:     MCNAPI void unload();
84:
85:     MCNAPI ~BedrockTexture();
86:     // NOLINTEND
87:
88: public:
89:     // constructor thunks
90:     // NOLINTBEGIN
91:     MCNAPI void* $ctor();
92:     // NOLINTEND
93:
94: public:
95:     // destructor thunk
96:     // NOLINTBEGIN
97:     MCNAPI void $dtor();
98:     // NOLINTEND
99: };
```

## mc/deps/minecraft_renderer/renderer/BedrockTextureData.h

SHA256: `b7e940739ef5d3e7d4caac18d9981d2cd0f38bfa40d3fbf041a6535ce2004c76`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core_graphics/TextureSetImageDescription.h"
7: #include "mc/deps/minecraft_renderer/renderer/IsMissingTexture.h"
8: #include "mc/deps/minecraft_renderer/renderer/TextureLoadState.h"
9: #include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
10: #include "mc/deps/renderer/hal/TextureDescription.h"
11:
12: struct BedrockTextureData {
13: public:
14:     // member variables
15:     // NOLINTBEGIN
16:     ::ll::TypedStorage<8, 16, ::mce::ClientTexture>             mClientTexture;
17:     ::ll::TypedStorage<4, 64, ::mce::TextureDescription>        mTextureDescription;
18:     ::ll::TypedStorage<1, 1, ::IsMissingTexture>                mIsMissingTexture;
19:     ::ll::TypedStorage<1, 1, ::TextureLoadState>                mTextureLoadState;
20:     ::ll::TypedStorage<8, 24, ::cg::TextureSetImageDescription> mTextureSetDescription;
21:     // NOLINTEND
22: };
```

## mc/deps/minecraft_renderer/renderer/TexturePtr.h

SHA256: `8f422c8b056d323ff2384ba770a8c9c15903c58beba824bb95d6bf727c27009d`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core_graphics/TextureSetLayerType.h"
7:
8: // auto generated forward declare list
9: // clang-format off
10: class BedrockTexture;
11: class ResourceLocation;
12: struct BedrockTextureData;
13: namespace mce { class TextureGroupBase; }
14: // clang-format on
15:
16: namespace mce {
17:
18: class TexturePtr {
19: public:
20:     // member variables
21:     // NOLINTBEGIN
22:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::BedrockTextureData const>> mClientTexture;
23:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::ResourceLocation>>         mResourceLocationPtr;
24:     // NOLINTEND
25:
26: public:
27:     // prevent constructor by default
28:     TexturePtr();
29:
30: public:
31:     // member functions
32:     // NOLINTBEGIN
33:     MCAPI TexturePtr(::std::shared_ptr<::mce::TextureGroupBase> group, ::ResourceLocation const& resourceLocation);
34:
35:     MCAPI TexturePtr(
36:         ::BedrockTexture const&   bedrockTexture,
37:         ::ResourceLocation const& resourceLocation,
38:         ::cg::TextureSetLayerType textureType
39:     );
40:
41:     MCAPI ~TexturePtr();
42:     // NOLINTEND
43:
44: public:
45:     // static variables
46:     // NOLINTBEGIN
47:     MCNAPI static ::mce::TexturePtr const& NONE();
48:
49:     MCAPI static ::BedrockTextureData const& mDefaultTextureData();
50:     // NOLINTEND
51:
52: public:
53:     // constructor thunks
54:     // NOLINTBEGIN
55:     MCAPI void* $ctor(::std::shared_ptr<::mce::TextureGroupBase> group, ::ResourceLocation const& resourceLocation);
56:
57:     MCAPI void* $ctor(
58:         ::BedrockTexture const&   bedrockTexture,
59:         ::ResourceLocation const& resourceLocation,
60:         ::cg::TextureSetLayerType textureType
61:     );
62:     // NOLINTEND
63:
64: public:
65:     // destructor thunk
66:     // NOLINTBEGIN
67:     MCFOLD void $dtor();
68:     // NOLINTEND
69: };
70:
71: } // namespace mce
```

## mc/deps/minecraft_renderer/resources/ClientTexture.h

SHA256: `08773b39299079744db3fa14c62555ff7f3c66d4d08a3d71b45f58b81f66c10e`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/checked_resource_service/ClientResourcePointer.h"
7: #include "mc/deps/renderer/hal/interface/Texture.h"
8:
9: // auto generated forward declare list
10: // clang-format off
11: namespace dragon { class ResolvedTextureResource; }
12: // clang-format on
13:
14: namespace mce {
15:
16: struct ClientTexture
17: : public ::mce::ClientResourcePointer<
18:       ::std::
19:           variant<::std::monostate, ::mce::Texture, ::mce::ClientResourcePointer<::dragon::ResolvedTextureResource>>> {
20: public:
21:     // ClientTexture inner types define
22:     using ClientResource = ::mce::ClientResourcePointer<
23:         ::std::
24:             variant<::std::monostate, ::mce::Texture, ::mce::ClientResourcePointer<::dragon::ResolvedTextureResource>>>;
25:
26: public:
27:     // prevent constructor by default
28:     ClientTexture();
29:
30: public:
31:     // member functions
32:     // NOLINTBEGIN
33:     MCNAPI explicit ClientTexture(
34:         ::mce::ClientResourcePointer<::std::variant<
35:             ::std::monostate,
36:             ::mce::Texture,
37:             ::mce::ClientResourcePointer<::dragon::ResolvedTextureResource>>>&& inner
38:     );
39:     // NOLINTEND
40:
41: public:
42:     // constructor thunks
43:     // NOLINTBEGIN
44:     MCNAPI void* $ctor(
45:         ::mce::ClientResourcePointer<::std::variant<
46:             ::std::monostate,
47:             ::mce::Texture,
48:             ::mce::ClientResourcePointer<::dragon::ResolvedTextureResource>>>&& inner
49:     );
50:     // NOLINTEND
51: };
52:
53: } // namespace mce
```

## mc/deps/shared_types/persona/ArmSizeType.h

SHA256: `b05620cd63401079b42ab87401b2b4dd985e811f7bf8474171c28a8ef26dc31a`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: namespace SharedTypes::persona {
6:
7: enum class ArmSizeType : uchar {
8:     Slim    = 0,
9:     Wide    = 1,
10:     Count   = 2,
11:     Unknown = 3,
12: };
13:
14: }
```

## mc/external/render_dragon/resources/ResourceBlockTemplate.h

SHA256: `d08e061b17968ae9af89a093b0a0623a7b516e3a61a545ab652869a9d0fdd770`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: #include "mc/deps/core/checked_resource_service/PerFrameHandleTracker.h"
6: #include "mc/deps/core/checked_resource_service/UncheckedHandleTracker.h"
7: #include "mc/deps/minecraft_renderer/resources/ResourceServiceTextureDescription.h"
8: #include "mc/external/render_dragon/resources/BufferDescription.h"
9: #include "mc/external/render_dragon/resources/ImageDescription.h"
10: #include "mc/external/render_dragon/resources/MaterialDescription.h"
11: #include "mc/external/render_dragon/resources/TextureDescription.h"
12:
13:
14: namespace dragon {
15: class ResolvedTextureResource;
16: class ResolvedImageResource;
17: class ResolvedMaterialResource;
18: struct ResolvedVertexBufferResource;
19: struct ResolvedIndexBufferResource;
20: struct ResolvedShaderBufferResource;
21: struct ResolvedAccelerationStructureResource;
22: } // namespace dragon
23:
24:
25: namespace mce {
26:
27: class Texture;
28: class ImmediateBuffer;
29:
30: template <typename T>
31: class ClientResourcePointer;
32:
33: template <typename T>
34: class ServerResourcePointer;
35:
36: class Buffer;
37:
38: template <typename T>
39: struct ResourceHandleTrackerValidator;
40:
41: template <typename T>
42: struct ResourceBlockTemplate {
43:     std::shared_ptr<typename ResourceHandleTrackerValidator<T>::DescriptionType> mDebugInfoBlock;
44:     typename ResourceHandleTrackerValidator<T>::TrackerType                      mTrackingBlock;
45:     std::unique_ptr<T>                                                           mResource;
46:
47:     ResourceBlockTemplate() : mDebugInfoBlock(), mTrackingBlock(), mResource(std::make_unique<T>()) {}
48:     ~ResourceBlockTemplate() = default;
49:
50:     void reset();
51:     T*   get() const;
52: };
53:
54: // ---- Texture ----
55: template <>
56: struct ResourceHandleTrackerValidator<dragon::ResolvedTextureResource> {
57:     using DescriptionType = dragon::TextureDescription;
58:     using TrackerType     = PerFrameHandleTracker;
59: };
60:
61: // ---- Image ----
62: template <>
63: struct ResourceHandleTrackerValidator<dragon::ResolvedImageResource> {
64:     using DescriptionType = dragon::ImageDescription;
65:     using TrackerType     = PerFrameHandleTracker;
66: };
67:
68: // ---- ImmediateBuffer ----
69: template <>
70: struct ResourceHandleTrackerValidator<mce::ImmediateBuffer> {
71:     using DescriptionType = dragon::BufferDescription;
72:     using TrackerType     = PerFrameHandleTracker;
73: };
74:
75:
76: template <>
77: struct ResourceHandleTrackerValidator<
78:     std::variant<std::monostate, mce::Texture, mce::ClientResourcePointer<dragon::ResolvedTextureResource>>> {
79:     using DescriptionType = mce::ResourceServiceTextureDescription;
80:     using TrackerType     = PerFrameHandleTracker;
81: };
82:
83:
84: template <>
85: struct ResourceHandleTrackerValidator<std::variant<
86:     std::monostate,
87:     mce::Buffer,
88:     mce::ClientResourcePointer<dragon::ResolvedVertexBufferResource>,
89:     mce::ClientResourcePointer<dragon::ResolvedIndexBufferResource>>> {
90:     using DescriptionType = dragon::BufferDescription;
91:     using TrackerType     = PerFrameHandleTracker;
92: };
93:
94: template <>
95: struct ResourceHandleTrackerValidator<dragon::ResolvedVertexBufferResource> {
96:     using DescriptionType = dragon::BufferDescription;
97:     using TrackerType     = UncheckedHandleTracker;
98: };
99:
100: template <>
101: struct ResourceHandleTrackerValidator<dragon::ResolvedIndexBufferResource> {
102:     using DescriptionType = dragon::BufferDescription;
103:     using TrackerType     = UncheckedHandleTracker;
104: };
105:
106: template <>
107: struct ResourceHandleTrackerValidator<dragon::ResolvedShaderBufferResource> {
108:     using DescriptionType = dragon::BufferDescription;
109:     using TrackerType     = UncheckedHandleTracker;
110: };
111:
112: template <>
113: struct ResourceHandleTrackerValidator<dragon::ResolvedAccelerationStructureResource> {
114:     using DescriptionType = dragon::BufferDescription;
115:     using TrackerType     = UncheckedHandleTracker;
116: };
117:
118: template <>
119: struct ResourceHandleTrackerValidator<dragon::ResolvedMaterialResource> {
120:     using DescriptionType = dragon::MaterialDescription;
121:     using TrackerType     = UncheckedHandleTracker;
122: };
123:
124: } // namespace mce
```

## mc/external/render_dragon/resources/ResourcePointer.h

SHA256: `0b32d14a21404a74ab179f2e80d5e0a2c0b937d9afecb06f34a8a3988ff8e050`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4: #include "mc/external/render_dragon/resources/ResourceBlockTemplate.h"
5:
6: namespace mce {
7:
8: template <typename T>
9: class ResourcePointer {
10: public:
11:     std::shared_ptr<ResourceBlockTemplate<T>> mResourcePointerBlock;
12:
13:     ResourcePointer() = default;
14:     explicit ResourcePointer(std::shared_ptr<ResourceBlockTemplate<T>> const& block)
15:     : mResourcePointerBlock(block) {} // [inferred]
16:
17:     ~ResourcePointer() = default;
18:
19:     bool isValid(ValidityCheckType validityCheckType) const {
20:         if (!mResourcePointerBlock) {
21:             return false;
22:         }
23:         return std::get<0>(mResourcePointerBlock->mTrackingBlock.Validate(validityCheckType));
24:     }
25:
26:     T*       get() const { return mResourcePointerBlock ? mResourcePointerBlock->get() : nullptr; }
27:     T*       operator->() const { return get(); }
28:     T&       operator*() const { return *get(); }
29:     explicit operator bool() const { return mResourcePointerBlock != nullptr; }
30:     void     reset() { mResourcePointerBlock.reset(); }
31:
32:     ResourcePointer(ResourcePointer const&)            = default;
33:     ResourcePointer(ResourcePointer&&)                 = default;
34:     ResourcePointer& operator=(ResourcePointer const&) = default;
35:     ResourcePointer& operator=(ResourcePointer&&)      = default;
36: };
37:
38: } // namespace mce
```

## mc/util/gltf/Image.h

SHA256: `92280e461b2169ad7dde893ffee5c2c16618734edec5543fd0cec3e8cd456fcb`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: namespace glTF {
6:
7: struct Image {
8: public:
9:     // Image inner types define
10:     enum class ImageMimeType : int {
11:         Png = 0,
12:     };
13:
14: public:
15:     // member variables
16:     // NOLINTBEGIN
17:     ::ll::UntypedStorage<8, 32> mUnkf74c3b;
18:     ::ll::UntypedStorage<4, 8>  mUnk6ff5fa;
19:     ::ll::UntypedStorage<4, 4>  mUnk8e80bf;
20:     ::ll::UntypedStorage<8, 32> mUnke1c26f;
21:     ::ll::UntypedStorage<4, 4>  mUnk6b4963;
22:     // NOLINTEND
23:
24: public:
25:     // prevent constructor by default
26:     Image& operator=(Image const&);
27:     Image(Image const&);
28:     Image();
29: };
30:
31: } // namespace glTF
```

## mc/util/ThreadOwner.h

SHA256: `69bc7dcc2946f47491ad5811ac975f15dccdcd993365f04d3fce0fe4239a0f2f`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: namespace Bedrock::Application {
6:
7: template <typename T0, int = 0>
8: class ThreadOwner {
9: public:
10:     T0              mObject;
11:     bool            mThreadIdInitialized{};
12:     std::thread::id mThreadId;
13:     uint            mThreadCheckIndex{};
14:
15: public:
16:     // prevent constructor by default
17:     ThreadOwner& operator=(ThreadOwner const&) = delete;
18:     ThreadOwner(ThreadOwner const&)            = delete;
19:     ThreadOwner()                              = delete;
20: };
21:
22: } // namespace Bedrock::Application
```

## mc/world/actor/animation/AnimationComponent.h

SHA256: `f719c56f438eb70d66819278afa6f62ef3fb060fa41f0b62111d59913bc0f362`

```cpp
50:         ::ll::TypedStorage<8, 8, void const*>                              mChildObjectKey;
51:         ::ll::TypedStorage<8, 56, ::MolangVariableMap>                     mMolangVariableMap;
52:         ::ll::TypedStorage<8, 16, ::std::shared_ptr<::AnimationComponent>> mChildAnimationComponent;
59:         MCNAPI ::std::shared_ptr<::AnimationComponent>&
68:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::ActorAnimationControllerStatePlayer>>
70:     ::ll::TypedStorage<8, 24, ::std::vector<::std::shared_ptr<::ActorAnimationPlayer>>> mComponentAnimationPlayers;
71:     ::ll::TypedStorage<8, 24, ::std::vector<::std::shared_ptr<::ActorAnimationControllerInfo>>>
73:     ::ll::TypedStorage<8, 64, ::std::unordered_map<::HashedString, ::ModelPartLocator>> mModelPartLocators;
75:     ::ll::TypedStorage<8, 504, ::RenderParams> mRenderParams;
77:     ::ll::TypedStorage<8, 520, ::RenderParams> mRenderParams;
79:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::ActorAnimationPlayer>>      mPlaySingleAnimation;
80:     ::ll::TypedStorage<8, 8, void*>                                           mModelRenderControllerCacheWasBuiltFrom;
81:     ::ll::TypedStorage<8, 16, ::std::weak_ptr<::CommonResourceDefinitionMap>> mCommonResourceDefinitionMap;
82:     ::ll::TypedStorage<8, 8, ::std::unordered_map<::HashedString, ::HashedString> const*> mParticleEffectMap;
83:     ::ll::TypedStorage<8, 64, ::std::function<void(::ActorAnimationPlayer&)>> mAnimationComponentInitFunction;
84:     ::ll::TypedStorage<8, 24, ::std::vector<::AnimationComponent::ChildAnimationComponentInfo>>
86:     ::ll::TypedStorage<8, 64, ::std::unordered_map<::SkeletalHierarchyIndex, ::std::vector<::BoneOrientation>>>
88:     ::ll::TypedStorage<1, 1, bool>                          mAnimationComponentInitialized;
89:     ::ll::TypedStorage<4, 4, ::AnimationComponentGroupType> mAnimationComponentGroupType;
90:     ::ll::TypedStorage<8, 8, ::AnimationComponentID>        mOwnerUUID;
91:     ::ll::TypedStorage<8, 8, int64>                         mLastUpdateFrame;
92:     ::ll::TypedStorage<8, 8, uint64>                        mLastReloadInitTimeStampClient;
93:     ::ll::TypedStorage<1, 1, bool>                          mApplyAnimations;
94:     ::ll::TypedStorage<1, 1, bool>                          mNeedToUpdateQueryableBoneOrientations;
152:     MCNAPI explicit AnimationComponent(::AnimationComponentArguments&& args);
154:     MCNAPI void _addAnimationToStatePlayer(
160:     MCNAPI ::RenderParams& _prepRenderParamsForActor(::Actor& actor);
162:     MCNAPI ::std::shared_ptr<::ActorAnimationPlayer> createAnimationPlayer(
169:     MCNAPI ::std::shared_ptr<::ActorAnimationControllerStatePlayer> editGlobalAnimationData(
178:     MCAPI ::std::shared_ptr<::ActorAnimationPlayer> findAnimation(::HashedString const& rawAnimationName);
180:     MCAPI ::std::shared_ptr<::ActorAnimationControllerPlayer>
183:     MCNAPI ::ModelPartLocator* getLocator(::HashedString const& locatorNameHash);
185:     MCAPI float getRegisteredAnimationLength(::std::string const& friendlyName) const;
187:     MCNAPI void initInstanceSpecificAnimationData(::MolangVariableMap* variableMap);
190:     MCNAPI void initializeServerAnimationComponent(
197:     MCAPI bool isAnimationRegistered(::HashedString const& friendlyName) const;
199:     MCNAPI ::std::shared_ptr<::ActorAnimationControllerStatePlayer> playAnimation(
206:     MCNAPI void serverUpdate(::Actor& actor);
209:     MCNAPI void setupDeltaTimeAndLifeTimeParams(bool incrementLifetime);
211:     MCNAPI bool tryRegisterAnimation(::HashedString const& friendlyName, ::ActorSkeletalAnimationPtr animation);
219:     MCNAPI static ::ApplyAnimationCache createBase(::Actor const* actor);
226:     MCNAPI static ::std::atomic<int64>& mClientFrameIndex();
228:     MCNAPI static ::std::atomic<int64>& mReloadTimeStampClient();
230:     MCNAPI static ::std::atomic<int64>& mServerFrameIndex();
237:     MCNAPI void* $ctor(::AnimationComponentArguments&& args);
245:     MCNAPI void $dtor();
252:     MCNAPI ::ClientAnimationComponent* $tryGetClient();
254:     MCNAPI void $visitApplyContext(
259:     MCNAPI void $initializeClientAnimationComponent(::std::function<void(::ActorAnimationPlayer&)>);
261:     MCNAPI void
265:     MCNAPI void $ensureClientAnimationComponentIsInitialized();
267:     MCNAPI void $setDirty();
269:     MCNAPI void $updateQueryableGeometryBoneOrientations();
272:     MCNAPI ::Matrix const* $getQueryableBoneOrientation(uint64) const;
274:     MCNAPI ::Matrix const* $getQueryableBoneOrientation(uint64 boneNameHash) const;
277:     MCNAPI ::gsl::span<::SkeletalHierarchyIndex const> $getSkeletalHierarchiesToProcess() const;
280:     MCNAPI float $_getActorRenderDeltaTime(::ActorRenderData const&) const;
282:     MCNAPI float $_getActorRenderDeltaTime(::ActorRenderData const& data) const;
291:     MCNAPI static void** $vftable();
```

## mc/world/actor/player/persona/ArmSize.h

SHA256: `42bd2d75de48371fc7b5ac06512a5bdd730f98aa2ce25133a3b763e85ebf23b6`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/shared_types/persona/ArmSizeType.h"
7:
8: // auto generated forward declare list
9: // clang-format off
10: namespace persona { struct SizeInfo; }
11: // clang-format on
12:
13: namespace persona {
14:
15: class ArmSize {
16: public:
17:     // ArmSize inner types define
18:     using SizeInfoList = ::std::unordered_map<::SharedTypes::persona::ArmSizeType, ::persona::SizeInfo>;
19:
20:     using Type = ::SharedTypes::persona::ArmSizeType;
21:
22: public:
23:     // static functions
24:     // NOLINTBEGIN
25: #ifdef LL_PLAT_C
26:     MCNAPI static ::std::string getStringFromType(::SharedTypes::persona::ArmSizeType armSizeType);
27: #endif
28:     // NOLINTEND
29:
30: public:
31:     // static variables
32:     // NOLINTBEGIN
33:     MCNAPI static ::std::unordered_map<::SharedTypes::persona::ArmSizeType, ::persona::SizeInfo> const& mInfoList();
34:     // NOLINTEND
35: };
36:
37: } // namespace persona
```

## mc/world/actor/player/SerializedSkinImpl.h

SHA256: `b384326d647cce2d196cad1e038d1118b11baecb48b3cfbfbb490688bd6e7b0e`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/math/Color.h"
7: #include "mc/deps/json/Value.h"
8: #include "mc/deps/shared_types/persona/ArmSizeType.h"
9: #include "mc/deps/shared_types/persona/PieceType.h"
10: #include "mc/resources/MinEngineVersion.h"
11: #include "mc/world/actor/player/SkinImage.h"
12: #include "mc/world/actor/player/TrustedSkinFlag.h"
13:
14: // auto generated forward declare list
15: // clang-format off
16: class AnimatedImageData;
17: class ConnectionRequest;
18: class SerializedPersonaPieceHandle;
19: class SubClientConnectionRequest;
20: class TintMapColor;
21: namespace mce { struct Image; }
22: // clang-format on
23:
24: class SerializedSkinImpl {
25: public:
26:     // member variables
27:     // NOLINTBEGIN
28:     ::ll::TypedStorage<8, 32, ::std::string>                                 mId;
29:     ::ll::TypedStorage<8, 32, ::std::string>                                 mFullId;
30:     ::ll::TypedStorage<8, 32, ::std::string>                                 mResourcePatch;
31:     ::ll::TypedStorage<8, 32, ::std::string>                                 mDefaultGeometryName;
32:     ::ll::TypedStorage<8, 48, ::SkinImage>                                   mSkinImage;
33:     ::ll::TypedStorage<8, 48, ::SkinImage>                                   mCapeImage;
34:     ::ll::TypedStorage<8, 24, ::std::vector<::AnimatedImageData>>            mSkinAnimatedImages;
35:     ::ll::TypedStorage<8, 16, ::Json::Value>                                 mGeometryData;
36:     ::ll::TypedStorage<8, 32, ::MinEngineVersion>                            mGeometryDataMinEngineVersion;
37:     ::ll::TypedStorage<8, 16, ::Json::Value>                                 mGeometryDataMutable;
38:     ::ll::TypedStorage<8, 32, ::std::string>                                 mAnimationData;
39:     ::ll::TypedStorage<8, 32, ::std::string>                                 mCapeId;
40:     ::ll::TypedStorage<8, 24, ::std::vector<::SerializedPersonaPieceHandle>> mPersonaPieces;
41:     ::ll::TypedStorage<1, 1, ::SharedTypes::persona::ArmSizeType>            mArmSizeType;
42:     ::ll::TypedStorage<8, 64, ::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor>> mPieceTintColors;
43:     ::ll::TypedStorage<4, 16, ::mce::Color>                                                            mSkinColor;
44:     ::ll::TypedStorage<1, 1, ::TrustedSkinFlag>                                                        mIsTrustedSkin;
45:     ::ll::TypedStorage<1, 1, bool>                                                                     mIsPremium;
46:     ::ll::TypedStorage<1, 1, bool>                                                                     mIsPersona;
47:     ::ll::TypedStorage<1, 1, bool>           mIsPersonaCapeOnClassicSkin;
48:     ::ll::TypedStorage<1, 1, bool>           mIsPrimaryUser;
49:     ::ll::TypedStorage<1, 1, bool>           mOverridesPlayerAppearance;
50:     ::ll::TypedStorage<8, 32, ::std::string> mProfileHash;
51:     // NOLINTEND
52:
53: public:
54:     // member functions
55:     // NOLINTBEGIN
56:     MCAPI SerializedSkinImpl();
57:
58:     MCAPI explicit SerializedSkinImpl(::ConnectionRequest const& request);
59:
60:     MCAPI explicit SerializedSkinImpl(::SubClientConnectionRequest const& request);
61:
62:     MCNAPI SerializedSkinImpl(
63:         ::std::string const&      name,
64:         ::std::string const&      resourcePatch,
65:         ::mce::Image const&       skinImage,
66:         ushort const&             skinImageWidth,
67:         ushort const&             skinImageHeight,
68:         ::mce::Image const&       capeImage,
69:         ushort const&             capeImageWidth,
70:         ushort const&             capeImageHeight,
71:         ::Json::Value&&           geometryData,
72:         ::MinEngineVersion const& geometryDataMinEngineVersion,
73:         ::std::string const&      animationData,
74:         ::std::string const&      capeId,
75:         bool                      isTrustedSkin,
76:         bool                      isPremium,
77:         bool                      isPersona,
78:         bool                      isPersonaCapeOnClassicSkin,
79:         bool                      isPrimaryUser,
80:         bool                      overridesPlayerAppearance
81:     );
82:
83:     MCAPI bool operator==(::SerializedSkinImpl const& rhs) const;
84:
85:     MCAPI void setAnimatedImageData(::std::vector<::AnimatedImageData> animatedImages);
86:
87: #ifdef LL_PLAT_C
88:     MCAPI void setCapeId(::std::string const& capeId);
89:
90:     MCAPI void setCapeImageData(::mce::Image const* image);
91:
92:     MCAPI void setImageData(::mce::Image const* image);
93: #endif
94:
95:     MCAPI void setPersonaAppearanceData(
96:         ::SharedTypes::persona::ArmSizeType const&                                     armSizeType,
97:         ::mce::Color const&                                                            skinColor,
98:         ::std::vector<::SerializedPersonaPieceHandle>                                  personaPieces,
99:         ::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor> const& pieceTintColors
100:     );
101:
102:     MCAPI void updateGeometryName();
103:     // NOLINTEND
104:
105: public:
106:     // constructor thunks
107:     // NOLINTBEGIN
108:     MCAPI void* $ctor();
109:
110:     MCAPI void* $ctor(::ConnectionRequest const& request);
111:
112:     MCAPI void* $ctor(::SubClientConnectionRequest const& request);
113:
114:     MCNAPI void* $ctor(
115:         ::std::string const&      name,
116:         ::std::string const&      resourcePatch,
117:         ::mce::Image const&       skinImage,
118:         ushort const&             skinImageWidth,
119:         ushort const&             skinImageHeight,
120:         ::mce::Image const&       capeImage,
121:         ushort const&             capeImageWidth,
122:         ushort const&             capeImageHeight,
123:         ::Json::Value&&           geometryData,
124:         ::MinEngineVersion const& geometryDataMinEngineVersion,
125:         ::std::string const&      animationData,
126:         ::std::string const&      capeId,
127:         bool                      isTrustedSkin,
128:         bool                      isPremium,
129:         bool                      isPersona,
130:         bool                      isPersonaCapeOnClassicSkin,
131:         bool                      isPrimaryUser,
132:         bool                      overridesPlayerAppearance
133:     );
134:     // NOLINTEND
135: };
```

## mc/world/actor/player/SerializedSkinRef.h

SHA256: `f6d273dd6dc6d4a1059ffff3759181455d0508ded0879a34c351ac0e333e4eec`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/shared_types/persona/ArmSizeType.h"
7: #include "mc/deps/shared_types/persona/PieceType.h"
8: #include "mc/util/ThreadOwner.h"
9: #include "mc/world/actor/player/TrustedSkinFlag.h"
10:
11: // auto generated forward declare list
12: // clang-format off
13: class AnimatedImageData;
14: class ConnectionRequest;
15: class MinEngineVersion;
16: class SerializedPersonaPieceHandle;
17: class SerializedSkinImpl;
18: class SubClientConnectionRequest;
19: class TintMapColor;
20: struct SkinImage;
21: namespace Json { class Value; }
22: namespace mce { class Color; }
23: namespace mce { struct Image; }
24: // clang-format on
25:
26: class SerializedSkinRef {
27: public:
28:     // SerializedSkinRef inner types define
29:     using SerializedSkinWrapper = ::Bedrock::Application::ThreadOwner<::SerializedSkinImpl, 0>;
30:
31: public:
32:     // member variables
33:     // NOLINTBEGIN
34:     ::ll::TypedStorage<8, 16, ::std::shared_ptr<::Bedrock::Application::ThreadOwner<::SerializedSkinImpl, 0>>>
35:         mSkinImpl;
36:     // NOLINTEND
37:
38: public:
39:     // prevent constructor by default
40:     SerializedSkinRef(SerializedSkinRef const&);
41:
42: public:
43:     // member functions
44:     // NOLINTBEGIN
45:     MCAPI SerializedSkinRef();
46:
47:     MCAPI explicit SerializedSkinRef(::ConnectionRequest const& connectionRequest);
48:
49:     MCAPI explicit SerializedSkinRef(::SubClientConnectionRequest const& request);
50:
51:     MCAPI SerializedSkinRef(
52:         ::std::string const&      name,
53:         ::std::string const&      resourcePatch,
54:         ::mce::Image const&       skinImage,
55:         ushort const&             skinImageWidth,
56:         ushort const&             skinImageHeight,
57:         ::mce::Image const&       capeImage,
58:         ushort const&             capeImageWidth,
59:         ushort const&             capeImageHeight,
60:         ::Json::Value&&           geometryData,
61:         ::MinEngineVersion const& geometryDataMinEngineVersion,
62:         ::std::string const&      animationData,
63:         ::std::string const&      capeId,
64:         bool                      isTrustedSkin,
65:         bool                      isPremium,
66:         bool                      isPersona,
67:         bool                      isPersonaCapeOnClassicSkin,
68:         bool                      isPrimaryUser,
69:         bool                      overridesPlayerAppearance
70:     );
71:
72: #ifdef LL_PLAT_C
73:     MCAPI int64 estimateSizeInBytes() const;
74: #endif
75:
76:     MCAPI bool isValid() const;
77:
78:     MCFOLD ::SerializedSkinRef& operator=(::SerializedSkinRef&& rhs);
79:
80:     MCAPI ::SerializedSkinRef& operator=(::SerializedSkinRef const& rhs);
81:
82:     MCAPI void setAnimatedImageData(::std::vector<::AnimatedImageData> animatedImages);
83:
84:     MCAPI void setAnimationData(::std::string const& animationData);
85:
86:     MCAPI void setArmSize(::SharedTypes::persona::ArmSizeType const& armSizeType);
87:
88:     MCAPI void setCapeId(::std::string const& capeId);
89:
90:     MCAPI void setCapeImageDataCereal(::SkinImage const& image);
91:
92:     MCAPI void setFullId(::std::string const& fullId);
93:
94: #ifdef LL_PLAT_C
95:     MCAPI void setGeometryData(::Json::Value data, ::MinEngineVersion minEngineVersion);
96: #endif
97:
98:     MCAPI void setGeometryDataMinEngineVersion(::MinEngineVersion minEngineVersion);
99:
100:     MCAPI void setId(::std::string const& id);
101:
102:     MCAPI void setImageDataCereal(::SkinImage const& image);
103:
104:     MCAPI void setIsTrustedSkinFlag(::TrustedSkinFlag const& isTrustedSkinFlag);
105:
106:     MCAPI void setPersonaAppearanceData(
107:         ::SharedTypes::persona::ArmSizeType const&                                     armSizeType,
108:         ::mce::Color const&                                                            skinColor,
109:         ::std::vector<::SerializedPersonaPieceHandle>                                  personaPieces,
110:         ::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor> const& pieceTintColors
111:     );
112:
113:     MCAPI void setPersonaPieces(::std::vector<::SerializedPersonaPieceHandle> const& personaPieces);
114:
115:     MCAPI void
116:     setPieceTintColors(::std::unordered_map<::SharedTypes::persona::PieceType, ::TintMapColor> const& pieceTintColors);
117:
118:     MCAPI void setProfileHash(::std::string const& profileHash);
119:
120:     MCAPI void setSkinColor(::mce::Color const& color);
121:
122:     MCAPI ~SerializedSkinRef();
123:     // NOLINTEND
124:
125: public:
126:     // static functions
127:     // NOLINTBEGIN
128:     MCAPI static ::SerializedSkinRef createTrustedDefaultSerializedSkin();
129:     // NOLINTEND
130:
131: public:
132:     // constructor thunks
133:     // NOLINTBEGIN
134:     MCAPI void* $ctor();
135:
136:     MCAPI void* $ctor(::ConnectionRequest const& connectionRequest);
137:
138:     MCAPI void* $ctor(::SubClientConnectionRequest const& request);
139:
140:     MCAPI void* $ctor(
141:         ::std::string const&      name,
142:         ::std::string const&      resourcePatch,
143:         ::mce::Image const&       skinImage,
144:         ushort const&             skinImageWidth,
145:         ushort const&             skinImageHeight,
146:         ::mce::Image const&       capeImage,
147:         ushort const&             capeImageWidth,
148:         ushort const&             capeImageHeight,
149:         ::Json::Value&&           geometryData,
150:         ::MinEngineVersion const& geometryDataMinEngineVersion,
151:         ::std::string const&      animationData,
152:         ::std::string const&      capeId,
153:         bool                      isTrustedSkin,
154:         bool                      isPremium,
155:         bool                      isPersona,
156:         bool                      isPersonaCapeOnClassicSkin,
157:         bool                      isPrimaryUser,
158:         bool                      overridesPlayerAppearance
159:     );
160:     // NOLINTEND
161:
162: public:
163:     // destructor thunk
164:     // NOLINTBEGIN
165:     MCFOLD void $dtor();
166:     // NOLINTEND
167: };
```

## mc/world/actor/player/SkinImage.h

SHA256: `3094ecf27e9ae7cb6f06c9e0ed026607a3f10b0243e1d774d826f120be941b7b`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/image/Image.h"
7:
8: struct SkinImage : public ::mce::Image {
9: public:
10:     // member functions
11:     // NOLINTBEGIN
12: #ifdef LL_PLAT_S
13:     MCNAPI bool operator==(::SkinImage const& rhs) const;
14: #endif
15:     // NOLINTEND
16: };
```

## mc/world/actor/player/SkinInfoData.h

SHA256: `9db6596955c63d3f7818a594549e99c3bf520e3a755dcb5621297d42b83eebe3`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/world/actor/player/SerializedSkinRef.h"
7:
8: // auto generated forward declare list
9: // clang-format off
10: namespace mce { struct Image; }
11: // clang-format on
12:
13: class SkinInfoData {
14: public:
15:     // member variables
16:     // NOLINTBEGIN
17:     ::ll::TypedStorage<8, 32, ::std::string>       mDefaultMeshName;
18:     ::ll::TypedStorage<8, 16, ::SerializedSkinRef> mSkin;
19:     ::ll::TypedStorage<1, 1, bool>                 mIsAlphaTest;
20:     ::ll::TypedStorage<1, 1, bool>                 mIsDirty;
21:     // NOLINTEND
22:
23: public:
24:     // virtual functions
25:     // NOLINTBEGIN
26:     virtual ~SkinInfoData();
27:
28:     virtual void
29:     updateSkin(::SerializedSkinRef const& skin, ::mce::Image const* skinData, ::mce::Image const* capeData) = 0;
30:
31:     virtual bool hasValidTexture() = 0;
32:     // NOLINTEND
33:
34: public:
35:     // destructor thunk
36:     // NOLINTBEGIN
37:     MCNAPI void $dtor();
38:     // NOLINTEND
39:
40: public:
41:     // vftables
42:     // NOLINTBEGIN
43:     MCNAPI static void** $vftable();
44:     // NOLINTEND
45: };
```

## mc/world/actor/RenderParams.h

SHA256: `a8517169f39fdf6be1b4495eea8098894f06c769f545b16b0f91ae7c449d5df8`

```cpp
1: #pragma once
2:
3: #include "mc/_HeaderOutputPredefine.h"
4:
5: // auto generated inclusion list
6: #include "mc/deps/core/math/Vec3.h"
7: #include "mc/deps/minecraft_renderer/game/ShadowContext.h"
8: #include "mc/util/MolangScriptArg.h"
9: #include "mc/world/actor/animation/AttachableSlotIndex.h"
10: #include "mc/world/level/BlockPos.h"
11: #include "mc/world/response/ResponseParameterContext.h"
12:
13: // auto generated forward declare list
14: // clang-format off
15: class Actor;
16: class AnimationComponent;
17: class Block;
18: class BlockSource;
19: class IBlockWorldGenAPI;
20: class ILevel;
21: class ItemStackBase;
22: class MolangVariableMap;
23: class ActorRenderData;
24: class BaseActorRenderContext;
25: class DataDrivenModel;
26: namespace ParticleSystem { class ParticleEmitter; }
27: // clang-format on
28:
29: class RenderParams {
30: public:
31:     // RenderParams inner types declare
32:     // clang-format off
33:     struct Flags;
34:     // clang-format on
35:
36:     // RenderParams inner types define
37:     struct Flags {
38:     public:
39:         // member variables
40:         // NOLINTBEGIN
41:         ::ll::TypedStorage<4, 4, uint> mIsChild;
42:         // NOLINTEND
43:     };
44:
45: public:
46:     // member variables
47:     // NOLINTBEGIN
48:     ::ll::TypedStorage<8, 8, ::BaseActorRenderContext*>           mBaseActorRenderContext;
49:     ::ll::TypedStorage<8, 8, ::MolangVariableMap*>                mVariables;
50:     ::ll::TypedStorage<8, 8, ::AnimationComponent*>               mAnimationComponent;
51:     ::ll::TypedStorage<8, 8, ::AnimationComponent*>               mRootAnimationComponent;
52:     ::ll::TypedStorage<8, 16, ::std::weak_ptr<::DataDrivenModel>> mModel;
53:     ::ll::TypedStorage<4, 4, ::ResponseParameterContext>          mSourceContext;
54:     ::ll::TypedStorage<8, 8, ::Actor*>                            mActor;
55:     ::ll::TypedStorage<8, 8, ::Actor*>                            mOther;
56:     ::ll::TypedStorage<8, 8, ::Actor*>                            mPlayer;
57:     ::ll::TypedStorage<8, 8, ::Actor*>                            mTarget;
58:     ::ll::TypedStorage<8, 8, ::Actor*>                            mParent;
59:     ::ll::TypedStorage<8, 8, ::Actor*>                            mBaby;
60:     ::ll::TypedStorage<8, 8, ::Actor*>                            mDamager;
61:     ::ll::TypedStorage<8, 8, ::ILevel*>                           mLevel;
62:     ::ll::TypedStorage<8, 8, ::ItemStackBase*>                    mItemStackBasePtr;
63:     ::ll::TypedStorage<8, 8, ::Block const*>                      mBlock;
64:     ::ll::TypedStorage<4, 12, ::BlockPos>                         mBlockPos;
65:     ::ll::TypedStorage<8, 8, ::BlockSource*>                      mBlockSource;
66:     ::ll::TypedStorage<8, 8, ::ActorRenderData*>                  mActorRenderData;
67:     ::ll::TypedStorage<8, 8, ::ParticleSystem::ParticleEmitter*>  mParticleEmitter;
68:     ::ll::TypedStorage<8, 8, ::IBlockWorldGenAPI*>                mBlockPlacementTarget;
69:     ::ll::TypedStorage<2, 2, ushort>                              mSubRenderLayerIndex;
70:     ::ll::TypedStorage<8, 64, ::std::function<float()>>           mRandomFunction;
71:     ::ll::TypedStorage<4, 4, float>                               mCameraDistance;
72:     ::ll::TypedStorage<1, 1, ::ShadowContext>                     mShadowContext;
73:     ::ll::TypedStorage<4, 32, float[8]>                           mParams;
74: #ifdef LL_PLAT_S
75:     ::ll::TypedStorage<8, 88, ::MolangScriptArg> mThisValue;
76:     ::ll::TypedStorage<8, 88, ::MolangScriptArg> mScratchValue;
77: #else // LL_PLAT_C
78:     ::ll::TypedStorage<8, 96, ::MolangScriptArg> mThisValue;
79:     ::ll::TypedStorage<8, 96, ::MolangScriptArg> mScratchValue;
80: #endif
81:     ::ll::TypedStorage<4, 4, float>                 mHeldItemScale;
82:     ::ll::TypedStorage<4, 4, ::RenderParams::Flags> mFlags;
83:     ::ll::TypedStorage<4, 12, ::Vec3>               mClickPos;
84:     ::ll::TypedStorage<4, 4, ::AttachableSlotIndex> mSlotIndex;
85:     ::ll::TypedStorage<1, 1, bool>                  mIsDitheringEnabled;
86:     // NOLINTEND
87:
88: #ifdef LL_PLAT_S
89: public:
90:     // prevent constructor by default
91:     RenderParams& operator=(RenderParams const&) = default;
92:     RenderParams()                               = default;
93:
94: #else // LL_PLAT_C
95: public:
96:     // prevent constructor by default
97:     RenderParams() = default;
98:
99: #endif
100: public:
101:     // member functions
102:     // NOLINTBEGIN
103:     MCNAPI RenderParams(::RenderParams const&);
104:
105:     MCAPI ::RenderParams& init(
106:         ::BaseActorRenderContext*            baseActorRenderContext,
107:         ::Actor*                             actor,
108:         ::AnimationComponent*                animationComponent,
109:         ::MolangVariableMap*                 variableMap,
110:         ::std::shared_ptr<::DataDrivenModel> model,
111:         float                                frameAlpha,
112:         float                                modelScale,
113:         bool                                 isDitheringEnabled
114:     );
115:
116: #ifdef LL_PLAT_C
117:     MCNAPI ::RenderParams& operator=(::RenderParams const&);
118: #endif
119:
120:     MCAPI ~RenderParams();
121:     // NOLINTEND
122:
123: public:
124:     // constructor thunks
125:     // NOLINTBEGIN
126:     MCNAPI void* $ctor(::RenderParams const&);
127:     // NOLINTEND
128:
129: public:
130:     // destructor thunk
131:     // NOLINTBEGIN
132:     MCAPI void $dtor();
133:     // NOLINTEND
134: };
```

## mc/world/actor/player/Player.h

SHA256: `2e1e5850d8520f0e26c774d006d7566bbe0fe32dfce5f3f3625b391504896f72`

```cpp
103: class SerializedSkinRef;
403:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::SerializedSkinRef>>         mSkin;
1080:     MCAPI void updateSkin(::SerializedSkinRef const& skin, int clientSubID);
```

## mc/client/game/IClientInstance.h

SHA256: `78627abb9be58deb1068237a37ac940ecbcde8b72a713fa9f4d8291d5ed1c370`

```cpp
131: class SkinRepository;
339:     virtual bool isValidCrossPlatformSkin(bool valueIfNull) const = 0;
341:     virtual bool isSelectedSkinInitialized() const = 0;
411:     virtual ::std::shared_ptr<::SkinRepository> getSkinRepository() const = 0;
748:     virtual void verifySkinApproval(
```

## mc/client/game/ClientInstance.h

SHA256: `17b6ab1b3a52ca218ac432bf38276910b271cc6017da75aed9ec9ebb712e01bd`

```cpp
140: class SkinRepository;
544:     virtual bool isValidCrossPlatformSkin(bool valueIfNull) const /*override*/;
546:     virtual bool isSelectedSkinInitialized() const /*override*/;
617:     virtual ::std::shared_ptr<::SkinRepository> getSkinRepository() const /*override*/;
956:     virtual void verifySkinApproval(
1544:     MCNAPI bool $isValidCrossPlatformSkin(bool valueIfNull) const;
1546:     MCNAPI bool $isSelectedSkinInitialized() const;
1616:     MCNAPI ::std::shared_ptr<::SkinRepository> $getSkinRepository() const;
1952:     MCNAPI void $verifySkinApproval(
```

## mc/client/network/LegacyClientNetworkHandler.h

SHA256: `d5323c276f7cc7af58e9391a99d11ca4bda393ad3a42eb069b578be0cd79f417`

```cpp
14: #include "mc/world/actor/player/SkinMemThresholds.h"
66: class PlayerSkinPacket;
69: class SerializedSkinRef;
111:     ::ll::TypedStorage<8, 8, ::std::unique_ptr<::IPersonaNetworkHandlerDelegate>>     mPersonaNetworkHandlerDelegate;
112:     ::ll::TypedStorage<8, 24, ::SkinMemThresholds>                                    mSkinMemThresholds;
213:     virtual void handle(::NetworkIdentifier const& source, ::PlayerSkinPacket const& packet) /*override*/;
278:     MCNAPI bool _shouldKeepSkinBasedOnMemory(::mce::UUID const& playerId, ::SerializedSkinRef const& skin) const;
379:     MCNAPI void $handle(::NetworkIdentifier const& source, ::PlayerSkinPacket const& packet);
```
