"""Crea los materiales de /Game/Materials. Lo ejecuta Scripts/jugar.sh con el editor de Unreal."""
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

# Ruido de valor en 2D, como métodos de un struct (un nodo Custom no admite funciones sueltas).
NOISE = """
struct FHera {
  float H(float2 p) { p = frac(p * float2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x * 7.13 + p.y); }
  float N(float2 p) { float2 i = floor(p), f = p - i; f = f * f * (3 - 2 * f);
    return lerp(lerp(H(i), H(i + float2(1, 0)), f.x), lerp(H(i + float2(0, 1)), H(i + float2(1, 1)), f.x), f.y); }
  float F(float2 p) { return N(p) * 0.55 + N(p * 2.7 + 11) * 0.3 + N(p * 6.1 + 23) * 0.15; }
} R;
"""


class Builder:
    def __init__(self, name):
        path = f"{FOLDER}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)
        self.name, self.y = name, 0
        self.m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        self.color = self.node(unreal.MaterialExpressionVertexColor)
        self.pos = self.node(unreal.MaterialExpressionWorldPosition)
        self.normal = self.node(unreal.MaterialExpressionVertexNormalWS)
        self.time = self.node(unreal.MaterialExpressionTime)

    def node(self, cls, x=-900):
        self.y += 160
        return mel.create_material_expression(self.m, cls, x, self.y)

    def set(self, **props):
        for key, value in props.items():
            self.m.set_editor_property(key, value)

    def hlsl(self, code, size, target, **inputs):
        """Nodo Custom conectado a una propiedad. inputs: nombre=(nodo, salida)."""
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
        if not mel.connect_material_property(n, "", target):
            raise RuntimeError(f"{self.name}: no se pudo conectar {target}")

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
    b = Builder("M_Terreno")
    b.set(tangent_space_normal=False)
    where = {"P": (b.pos, "")}
    b.hlsl(NOISE + "float n = R.F(P.xy * 0.018 + P.z * 0.007), g = R.N(P.xy * 0.13 + P.z * 0.05);"
           "return C * (0.72 + 0.42 * n + 0.2 * g);", 3, MP.MP_BASE_COLOR, **rgb(b), **where)
    b.hlsl(NOISE + "float2 q = P.xy * 0.05 + P.z * 0.03; float e = 0.2, h = R.F(q);"
           "return normalize(N + float3(h - R.F(q + float2(e, 0)), h - R.F(q + float2(0, e)), 0) * 1.3);", 3, MP.MP_NORMAL, N=(b.normal, ""), **where)
    # La arena mojada junto al agua brilla.
    b.hlsl("return lerp(0.35, 0.93, saturate((P.z - 4) / 40));", 1, MP.MP_ROUGHNESS, **where)
    b.const(0.3, MP.MP_SPECULAR)
    b.done()


def foliage():
    b = Builder("M_Follaje")
    b.set(two_sided=True, tangent_space_normal=False, shading_model=SHADING.MSM_TWO_SIDED_FOLIAGE)
    side = b.node(unreal.MaterialExpressionTwoSidedSign)
    b.hlsl("return C;", 3, MP.MP_BASE_COLOR, **rgb(b))
    b.hlsl("return C * float3(0.75, 0.8, 0.3);", 3, MP.MP_SUBSURFACE_COLOR, **rgb(b))
    b.hlsl("return N * S;", 3, MP.MP_NORMAL, N=(b.normal, ""), S=(side, ""))  # la hierba comparte la normal del suelo por ambas caras
    b.const(0.75, MP.MP_ROUGHNESS)
    b.const(0.25, MP.MP_SPECULAR)
    b.hlsl("float g = sin(T * 0.7 + P.x * 0.0011 + P.y * 0.0007) * 0.5 + 0.7, s = sin(T * 2.3 + P.x * 0.012 + P.y * 0.009), f = sin(T * 6.1 + P.x * 0.05);"
           "return W * float3((s * 7 + f * 1.5) * g + 4 * g, (s * 4 - f) * g, -abs(s) * 2);", 3, MP.MP_WORLD_POSITION_OFFSET,
           P=(b.pos, ""), T=(b.time, ""), W=(b.color, "A"))
    b.done()


def prop():
    b = Builder("M_Objeto")
    b.hlsl(NOISE + "float n = R.F(P.xy * 0.03 + P.z * 0.041) + 0.5 * R.N(P.xy * 0.004 + P.z * 0.15); return C * (0.78 + 0.34 * n);", 3, MP.MP_BASE_COLOR, P=(b.pos, ""), **rgb(b))
    b.const(0.62, MP.MP_ROUGHNESS)
    b.done()


def fur():
    b = Builder("M_Pelo")
    b.set(shading_model=SHADING.MSM_CLOTH)
    b.hlsl("return C;", 3, MP.MP_BASE_COLOR, **rgb(b))
    b.hlsl("return C * 0.6 + 0.08;", 3, MP.MP_SUBSURFACE_COLOR, **rgb(b))
    if hasattr(MP, "MP_CUSTOM_DATA0"):  # intensidad del brillo de tela
        b.const(0.5, MP.MP_CUSTOM_DATA0)
    # Trufa y pupilas son casi negras: que brillen como algo húmedo.
    b.hlsl("return dot(C, 1) < 0.045 ? 0.12 : 0.78;", 1, MP.MP_ROUGHNESS, **rgb(b))
    b.done()


def gold():
    b = Builder("M_Oro")
    b.hlsl("return C;", 3, MP.MP_BASE_COLOR, **rgb(b))
    b.hlsl("return C * (0.25 + 0.2 * sin(T * 3));", 3, MP.MP_EMISSIVE_COLOR, T=(b.time, ""), **rgb(b))
    b.const(1.0, MP.MP_METALLIC)
    b.const(0.22, MP.MP_ROUGHNESS)
    b.done()


def glow():
    b = Builder("M_Brillo")
    b.hlsl("return C;", 3, MP.MP_BASE_COLOR, **rgb(b))
    b.hlsl("return C * 14;", 3, MP.MP_EMISSIVE_COLOR, **rgb(b))
    b.done()


def water():
    b = Builder("M_Agua")
    b.set(blend_mode=BLEND.BLEND_TRANSLUCENT, tangent_space_normal=False, two_sided=True,
          translucency_lighting_mode=LIGHTING.TLM_SURFACE_PER_PIXEL_LIGHTING, screen_space_reflections=True)
    common = {"P": (b.pos, ""), "T": (b.time, "")}
    depth = {"D": (b.color, "A")}  # 0 en la orilla, 1 en mar abierto
    foam = NOISE + "float n = R.F(P.xy * 0.022 + float2(T * 0.25, -T * 0.18)); float w = 0.10 + 0.045 * sin(T * 1.1 + P.x * 0.002);"\
        "float f = saturate((w - D) * 14) * smoothstep(0.42, 0.62, n + (w - D));"
    b.hlsl(foam + "return lerp(C, float3(0.92, 0.97, 1), f);", 3, MP.MP_BASE_COLOR, **rgb(b), **common, **depth)
    b.hlsl(foam + "return max(lerp(0.38, 0.97, saturate(D * 1.4)), f * 0.95);", 1, MP.MP_OPACITY, **common, **depth)
    b.hlsl(NOISE + "float2 a = P.xy * 0.006 + T * float2(0.35, 0.2), c = P.xy * 0.017 - T * float2(0.3, 0.42); float e = 0.15;"
           "float2 g = float2(R.F(a + float2(e, 0)) - R.F(a - float2(e, 0)), R.F(a + float2(0, e)) - R.F(a - float2(0, e)))"
           " + 0.6 * float2(R.F(c + float2(e, 0)) - R.F(c - float2(e, 0)), R.F(c + float2(0, e)) - R.F(c - float2(0, e)));"
           "float fade = saturate(1 - length(P.xy) / 90000); return normalize(float3(-g * 0.75 * fade, 1));", 3, MP.MP_NORMAL, **common)
    b.hlsl("return float3(0, 0, D * (5 * sin(T * 1.2 + P.x * 0.004) + 4 * sin(T * 0.9 + P.y * 0.0053 + P.x * 0.0017)));", 3, MP.MP_WORLD_POSITION_OFFSET, **common, **depth)
    b.const(0.06, MP.MP_ROUGHNESS)
    b.const(0.5, MP.MP_SPECULAR)
    b.done()


for make in (terrain, foliage, prop, fur, gold, glow, water):
    make()
unreal.log("HERA: materiales listos")
