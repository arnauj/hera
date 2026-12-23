"""Crea los materiales de /Game/Materials. Lo ejecuta Scripts/jugar.sh con el editor de Unreal."""
from pathlib import Path

import unreal

mel = unreal.MaterialEditingLibrary


class Enum:
    """Accede a un enum sin depender de dónde pone cada versión los guiones bajos (FLOAT3 / FLOAT_3)."""

    def __init__(self, enum):
        self._names = {n.replace("_", "").upper(): getattr(enum, n) for n in dir(enum) if not n.startswith("_")}

    def __getattr__(self, name):
        try:
            return self._names[name.replace("_", "").upper()]
        except KeyError:
            raise AttributeError(name)


MP = Enum(unreal.MaterialProperty)
OUTPUT = Enum(unreal.CustomMaterialOutputType)
SHADING = Enum(unreal.MaterialShadingModel)
BLEND = Enum(unreal.BlendMode)
LIGHTING = Enum(unreal.TranslucencyLightingMode)
FOLDER = "/Game/Materials"

SOURCE = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "Texturas"


def import_masks():
    """Importa los PNG como datos lineales, sin detección de normales ni conversión sRGB."""
    masks = {}
    for name in ("Suelo", "Objetos", "Fibras", "Detalles", "Luz", "Agua"):
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", str(SOURCE / f"T_{name}.png"))
        task.set_editor_property("destination_path", FOLDER)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("replace_existing_settings", True)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        paths = task.get_editor_property("imported_object_paths")
        if not paths:
            raise RuntimeError(f"No se pudo importar T_{name}")
        texture = unreal.EditorAssetLibrary.load_asset(paths[0])
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        texture.set_editor_property("srgb", False)
        if not unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False):
            raise RuntimeError(f"No se pudo guardar T_{name}")
        masks[name] = texture
    return masks


class Builder:
    def __init__(self, name, mask):
        path = f"{FOLDER}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)
        self.name, self.y = name, 0
        self.m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        self.color = self.node(unreal.MaterialExpressionVertexColor)
        self.pos = self.node(unreal.MaterialExpressionWorldPosition)
        self.time = self.node(unreal.MaterialExpressionTime)
        self.tex = self.node(unreal.MaterialExpressionTextureObject)
        self.tex.set_editor_property("texture", masks[mask])
        self.tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        self.uv = self.node(unreal.MaterialExpressionTextureCoordinate)
        self.zl = self.node(unreal.MaterialExpressionTextureCoordinate)
        self.zl.set_editor_property("coordinate_index", 1)

    def node(self, cls, x=-900):
        self.y += 160
        return mel.create_material_expression(self.m, cls, x, self.y)

    def set(self, **props):
        for key, value in props.items():
            self.m.set_editor_property(key, value)

    def hlsl(self, code, size, target=None, **inputs):
        """Crea un nodo Custom reutilizable y, si procede, lo conecta a una propiedad."""
        n = self.node(unreal.MaterialExpressionCustom, -400)
        n.set_editor_property("code", code)
        n.set_editor_property("output_type", getattr(OUTPUT, f"CMOT_FLOAT{size}"))
        pins = []
        for key in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", key)
            pins.append(pin)
        n.set_editor_property("inputs", pins)
        for key, (src, out) in inputs.items():
            if not mel.connect_material_expressions(src, out, n, key):
                raise RuntimeError(f"{self.name}: no se pudo conectar {key}")
        if target is not None and not mel.connect_material_property(n, "", target):
            raise RuntimeError(f"{self.name}: no se pudo conectar {target}")
        return n, ""

    def project(self, meters):
        # UV0 y UV1.x forman la posición de reposo. UV2 guarda las normales al cuadrado.
        weights = self.node(unreal.MaterialExpressionTextureCoordinate)
        weights.set_editor_property("coordinate_index", 2)
        return self.hlsl(f"""
            float3 q = float3(UV, ZL.x) / {meters};
            float3 w = float3(W, saturate(1 - W.x - W.y));
            w *= w;
            w /= max(0.001, w.x + w.y + w.z);
            return Texture2DSample(Tex, TexSampler, q.yz).rgb * w.x
                 + Texture2DSample(Tex, TexSampler, q.xz).rgb * w.y
                 + Texture2DSample(Tex, TexSampler, q.xy).rgb * w.z;
        """, 3, UV=(self.uv, ""), ZL=(self.zl, ""), W=(weights, ""), Tex=(self.tex, ""))

    def vertex_normal(self):
        # VertexNormalWS se evalúa en el sombreador de vértices.
        normal = self.node(unreal.MaterialExpressionVertexNormalWS)
        interpolator = self.node(unreal.MaterialExpressionVertexInterpolator)
        if not mel.connect_material_expressions(normal, "", interpolator, ""):
            raise RuntimeError(f"{self.name}: no se pudo interpolar la normal")
        return interpolator, ""

    def relief(self, height, cm):
        # Gradiente sobre la superficie, sin necesitar tangentes en la malla procedural.
        self.set(tangent_space_normal=False)
        self.hlsl(f"""
            float3 dx = ddx(P), dy = ddy(P);
            float3 r1 = cross(dy, N), r2 = cross(N, dx);
            float det = dot(dx, r1);
            float3 grad = (ddx(H) * r1 + ddy(H) * r2) * sign(det) / max(abs(det), 0.00001);
            return normalize(N - grad * {cm});
        """, 3, MP.MP_NORMAL, H=height, N=self.vertex_normal(), P=(self.pos, ""))

    def const(self, value, target):
        n = self.node(unreal.MaterialExpressionConstant, -400)
        n.set_editor_property("r", value)
        mel.connect_material_property(n, "", target)

    def done(self):
        mel.recompile_material(self.m)
        if not unreal.EditorAssetLibrary.save_loaded_asset(self.m):
            raise RuntimeError(f"No se pudo guardar {self.name}")
        unreal.log(f"Material creado: {self.name}")


def rgb(b):
    return {"C": (b.color, "")}


def terrain():
    b = Builder("M_Terreno", "Suelo")
    # El camino usa el mismo grano que la arena. La segunda escala disimula la repetición.
    height = b.hlsl("""
        float3 w = float3(saturate(1 - ZL.y - Rock), ZL.y, Rock);
        return dot(lerp(Fine, Broad, 0.26), w);
    """, 1, Fine=b.project(2.6), Broad=b.project(7.7), Rock=(b.color, "A"), ZL=(b.zl, ""))
    b.hlsl("return C * (0.36 + 1.28 * H);", 3, MP.MP_BASE_COLOR, H=height, **rgb(b))
    b.relief(height, 1.35)
    b.hlsl("return lerp(0.33, 0.93, saturate((P.z - 4) / 40)) - 0.12 * (H - 0.5);",
           1, MP.MP_ROUGHNESS, P=(b.pos, ""), H=height)
    b.const(0.3, MP.MP_SPECULAR)
    b.done()


def foliage():
    b = Builder("M_Follaje", "Fibras")
    b.set(two_sided=True, tangent_space_normal=False, shading_model=SHADING.MSM_TWO_SIDED_FOLIAGE)
    side = b.node(unreal.MaterialExpressionTwoSidedSign)
    color = b.hlsl("""
        bool sail = ZL.y > 0.5;
        float2 coord = sail ? float2(UV.x, ZL.x) * 1.8 : UV;
        float3 m = Texture2DSample(Tex, TexSampler, coord).rgb;
        return C * (sail ? 0.62 + 0.76 * m.g : 0.33 + 1.34 * m.b);
    """, 3, MP.MP_BASE_COLOR, UV=(b.uv, ""), ZL=(b.zl, ""), Tex=(b.tex, ""), **rgb(b))
    b.hlsl("return Tint * float3(0.75, 0.8, 0.3);", 3, MP.MP_SUBSURFACE_COLOR, Tint=color)
    b.hlsl("return N * S;", 3, MP.MP_NORMAL, N=b.vertex_normal(), S=(side, ""))
    b.const(0.75, MP.MP_ROUGHNESS)
    b.const(0.25, MP.MP_SPECULAR)
    b.hlsl("float g = sin(T * 0.7 + P.x * 0.0011 + P.y * 0.0007) * 0.5 + 0.7, s = sin(T * 2.3 + P.x * 0.012 + P.y * 0.009), f = sin(T * 6.1 + P.x * 0.05);"
           "return W * float3((s * 7 + f * 1.5) * g + 4 * g, (s * 4 - f) * g, -abs(s) * 2);", 3, MP.MP_WORLD_POSITION_OFFSET,
           P=(b.pos, ""), T=(b.time, ""), W=(b.color, "A"))
    b.done()


def prop():
    b = Builder("M_Objeto", "Objetos")
    height = b.hlsl("return ZL.y < 0.5 ? M.r : (ZL.y < 1.5 ? M.g : M.b);",
                    1, M=b.project(1.75), ZL=(b.zl, ""))
    b.hlsl("return C * (0.33 + 1.34 * H);", 3, MP.MP_BASE_COLOR, H=height, **rgb(b))
    b.hlsl("return (ZL.y < 0.5 ? 0.74 : 0.92) - 0.19 * H;", 1, MP.MP_ROUGHNESS, H=height, ZL=(b.zl, ""))
    b.relief(height, 0.85)
    b.done()


def detail():
    b = Builder("M_Detalle", "Detalles")
    height = b.hlsl("""
        if (ZL.y < 0.5) return M.r;
        if (ZL.y < 1.5) return M.g;
        return ZL.y < 2.5 ? M.b : 0.5;
    """, 1, M=b.project(0.56), ZL=(b.zl, ""))
    b.hlsl("return C * (1 + (H - 0.5) * (ZL.y < 1.5 ? 1.1 : 0.42));",
           3, MP.MP_BASE_COLOR, H=height, ZL=(b.zl, ""), **rgb(b))
    b.hlsl("return ZL.y > 1.5 && ZL.y < 2.5 ? 0.78 : 0.0;", 1, MP.MP_METALLIC, ZL=(b.zl, ""))
    b.hlsl("""
        if (ZL.y > 2.5) return 0.12;
        float r = ZL.y < 0.5 ? 0.40 : (ZL.y < 1.5 ? 0.86 : 0.28);
        return r + (0.5 - H) * 0.25;
    """, 1, MP.MP_ROUGHNESS, H=height, ZL=(b.zl, ""))
    b.done()


def fur():
    b = Builder("M_Pelo", "Fibras")
    b.set(shading_model=SHADING.MSM_CLOTH)
    color = b.hlsl("""
        if (ZL.y > 1.5) return C;
        return C * (0.45 + 1.1 * (ZL.y < 0.5 ? M.r : M.g));
    """, 3, MP.MP_BASE_COLOR, M=b.project(0.30), ZL=(b.zl, ""), **rgb(b))
    b.hlsl("return Tint * 0.6 + 0.08;", 3, MP.MP_SUBSURFACE_COLOR, Tint=color)
    if hasattr(MP, "MP_CUSTOM_DATA0"):
        b.hlsl("return ZL.y > 1.5 ? 0.0 : 0.5;", 1, MP.MP_CUSTOM_DATA0, ZL=(b.zl, ""))
    b.hlsl("return ZL.y > 1.5 ? 0.12 : 0.78;", 1, MP.MP_ROUGHNESS, ZL=(b.zl, ""))
    b.done()


def gold():
    b = Builder("M_Oro", "Detalles")
    metal = b.project(0.7)
    b.hlsl("return C * (0.75 + 0.5 * M.b);", 3, MP.MP_BASE_COLOR, M=metal, **rgb(b))
    b.hlsl("return C * (0.25 + 0.2 * sin(T * 3));", 3, MP.MP_EMISSIVE_COLOR, T=(b.time, ""), **rgb(b))
    b.const(1.0, MP.MP_METALLIC)
    b.hlsl("return 0.1 + M.b * 0.24;", 1, MP.MP_ROUGHNESS, M=metal)
    b.done()


def glow():
    b = Builder("M_Brillo", "Luz")
    b.hlsl("return C;", 3, MP.MP_BASE_COLOR, **rgb(b))
    b.hlsl("""
        float pulse = sin(T * 2.0 + M.g * 6.28);
        if (ZL.y < 0.5) return C * (2 + 11 * M.g + 1.5 * pulse);
        if (ZL.y < 1.5) return C * float3(1, 0.25 + M.r, M.r) * (1 + 20 * M.r * M.r + pulse);
        return C * (4 + 16 * M.b);
    """, 3, MP.MP_EMISSIVE_COLOR, M=b.project(1.3), ZL=(b.zl, ""), T=(b.time, ""), **rgb(b))
    b.done()


def trail():
    # Luz translúcida: tapa un poco el fondo para que el color no se lave a pleno sol. El alfa la desvanece.
    b = Builder("M_Estela", "Luz")
    b.set(blend_mode=BLEND.BLEND_TRANSLUCENT, shading_model=SHADING.MSM_UNLIT, two_sided=True)
    b.hlsl("""
        float a = Texture2DSample(Tex, TexSampler, float2(P.x + P.y, P.z * 1.7) / 160 - T * float2(0.9, 0.35)).g;
        float core = A * A * A;
        return lerp(C, float3(1, 0.9, 0.6), core * 0.5) * (1.4 + 7 * core) * (0.65 + 0.7 * a);
    """, 3, MP.MP_EMISSIVE_COLOR, Tex=(b.tex, ""), P=(b.pos, ""), T=(b.time, ""), A=(b.color, "A"), **rgb(b))
    b.hlsl("return saturate(A * 1.7);", 1, MP.MP_OPACITY, A=(b.color, "A"))
    b.done()


def water():
    b = Builder("M_Agua", "Agua")
    b.set(blend_mode=BLEND.BLEND_TRANSLUCENT, tangent_space_normal=False, two_sided=True,
          translucency_lighting_mode=LIGHTING.TLM_SURFACE_PER_PIXEL_LIGHTING, screen_space_reflections=True)
    common = {"P": (b.pos, ""), "T": (b.time, "")}
    depth = {"D": (b.color, "A")}
    waves = b.hlsl("""
        float3 a = Texture2DSample(Tex, TexSampler, P.xy / 830 + T * float2(0.041, 0.016)).rgb;
        float3 b = Texture2DSample(Tex, TexSampler, P.yx / 345 - T * float2(0.024, 0.049)).grb;
        return lerp(a, b, 0.4);
    """, 3, Tex=(b.tex, ""), **common)
    foam = b.hlsl("""
        float w = 0.10 + 0.045 * sin(T * 1.1 + P.x * 0.002);
        return saturate((w - D) * 14) * smoothstep(0.43, 0.72, Waves.b + w - D);
    """, 1, Waves=waves, **common, **depth)
    b.hlsl("return lerp(C, float3(0.92, 0.97, 1), F.xxx);", 3, MP.MP_BASE_COLOR, F=foam, **rgb(b))
    b.hlsl("return max(lerp(0.38, 0.97, saturate(D * 1.4)), F * 0.95);", 1, MP.MP_OPACITY, F=foam, **depth)
    b.hlsl("return normalize(float3((Waves.rg - 0.5) * 0.85 * saturate(1 - length(P.xy) / 90000), 1));",
           3, MP.MP_NORMAL, Waves=waves, P=(b.pos, ""))
    b.hlsl("return float3(0, 0, D * (5 * sin(T * 1.2 + P.x * 0.004) + 4 * sin(T * 0.9 + P.y * 0.0053 + P.x * 0.0017)));", 3, MP.MP_WORLD_POSITION_OFFSET, **common, **depth)
    b.hlsl("return 0.06 + 0.45 * F;", 1, MP.MP_ROUGHNESS, F=foam)
    b.const(0.5, MP.MP_SPECULAR)
    b.done()


masks = import_masks()
for make in (terrain, foliage, prop, detail, fur, gold, glow, trail, water):
    make()
unreal.log("HERA: materiales listos")
