"""Build the archer's corneal film, right-side scarf adjustment and final sculpt.

The eye shape, joint weights and rig remain unchanged. A second authored pass
fits the hair roots and lashes and carries the scar directly on the cheek.
"""
import argparse

import numpy as np

from portrait_gltf import HERE, Model, Output, normals

FILM = {"baseColorFactor": [.052, .064, .076, .042], "roughnessFactor": .09}
ARCHER_HIDDEN = ["Cornea", "Madder", "Skin", "Hair", "Detail", "Groom", "Chestnut"]
ARCHER_OVERLAYS = ["Cornea", "Madder", "Skin", "Hair", "Lashes", "Iris"]


def scarf(data, faces):
    p = data["POSITION"] * 100.
    x, y, z = p.T
    # Ease the tightly tucked cloth away from her right temple and braid.
    # Both areas belong to the head. The loose tail and knot stay put.
    temple = np.exp(-((x + 7.7) / 3.)**2 - ((y - 165.8) / 3.6)**2 - ((z - 2.8) / 3.9)**2)
    braid = np.exp(-((x + 7.5) / 3.3)**2 - ((y - 154.6) / 4.8)**2 - ((z + 6.0) / 3.7)**2)
    temple[temple < .02] = 0
    braid[braid < .02] = 0
    p += temple[:, None] * [-.33, .10, 0] + braid[:, None] * [-1.18, .12, -1.03]
    # Weld the compressed, nearly coincident vertices at the crown.
    crown = (p[:, 1] > 171.995) & (np.hypot(p[:, 0], p[:, 2] - 3.2) < .1)
    p[crown] = [0, 172, 3.2]
    changed = (temple + braid > 0) | crown
    data["POSITION"][changed] = p[changed] * .01
    # The 48 thin, inward-facing triangles at the old rim collapse when the
    # cap is closed. Keep only the outward-facing fan and its live vertices.
    faces = faces[crown[faces].sum(axis=1) < 2]
    rebuilt = normals(data["POSITION"], faces, weld=True)
    data["NORMAL"][changed] = rebuilt[changed]
    keep, compact = np.unique(faces.ravel(), return_inverse=True)
    return {k: a[keep] for k, a in data.items()}, compact.reshape(-1, 3), keep


def make_archer(publish=False, refit=True):
    name = "eudokia"
    src = Model.source(name)
    out = Output(name, src)
    key = "Cornea"
    data, faces = src.surface(key)
    material = out.remap(key)
    material["pbrMetallicRoughness"].update(FILM)
    out.append(key, data, faces, material)
    hidden = [key]
    if refit:
        cloth, stitches = src.surface("Madder")
        cloth, stitches, _ = scarf(cloth, stitches)
        out.append("Madder", cloth, stitches, out.remap("Madder"))
        hidden.append("Madder")
    out.save(hidden, publish)
    model = Model(HERE / ("out" if publish else "work") / "toxotes" / "face.glb")
    check_archer(src, model, ARCHER_HIDDEN if refit else ["Cornea"])


def clearance(src, cloth, faces):
    """Estimate local wrap depth along the two offending camera directions.

    Project the original scalp and braid-root samples onto the outermost
    cloth triangle. Return the smallest signed gap for each in millimetres.
    This measures specific rest-pose patches, not whole-mesh collision.
    """
    patches = [
        ("Skin", [-1, 0, 0], 165.8, 3., 2.6, 4.2),
        ("Hair", [-1, 0, -.87], 154.8, 1.8, -6.1, 1.25),
    ]
    gaps = {}
    for label, view, y0, height, z0, depth in patches:
        body = src.surface(label)[0]["POSITION"] * 100.
        x, y, z = body.T
        region = (x < -5) & (abs(y - y0) < height) & (abs(z - z0) < depth)
        view = view / np.linalg.norm(view)
        frame = np.array([np.cross([0, 1, 0], view), [0, 1, 0], view]).T
        points = body[region] @ frame
        projected = ((cloth * 100.) @ frame)[faces]
        p = projected[np.all(projected[:, :, 2] > 0, axis=1)]
        p = p[(p[:, :, 1].min(axis=1) < points[:, 1].max()) &
              (p[:, :, 1].max(axis=1) > points[:, 1].min())]
        tri = np.concatenate((p[:, :, :2], np.ones((*p.shape[:2], 1))), axis=-1)
        valid = abs(np.linalg.det(tri)) > 1.e-6
        samples = np.column_stack((points[:, :2], np.ones(len(points))))
        weights = np.einsum("ij,njk->ink", samples, np.linalg.inv(tri[valid]))
        values = np.einsum("ink,nk->in", weights, p[valid, :, 2])
        values[weights.min(axis=2) < -1.e-6] = -np.inf
        minimum = (values.max(axis=1) - points[:, 2]).min() * 10.
        assert np.isfinite(minimum)
        gaps[label] = round(float(minimum), 3)
    return gaps


def check_archer(src, model, hidden):
    assert hidden in (["Cornea"], ARCHER_HIDDEN)
    mapping = {"Cornea": "Eudokia_Cornea"}
    if hidden == ARCHER_HIDDEN:
        mapping.update(Madder="Eudokia_Madder", Skin="Eudokia_Skin",
                       Hair="Eudokia_Hair", Groom="Eudokia_Lashes", Chestnut="Eudokia_Iris")
    assert list(model.meshes) == list(mapping.values())
    assert src.joints == model.joints and np.array_equal(src.bind, model.bind)
    results = {}
    for label in mapping:
        attrs, triangles = src.surface(label)
        key = mapping[label]
        material = model.material(key)
        data, faces = model.surface(key)
        if label == "Madder":
            original = attrs["POSITION"].copy()
            attrs, triangles, keep = scarf(attrs, triangles)
            changed = np.any(original[keep] != attrs["POSITION"], axis=1)
            assert changed.sum() < .16 * len(keep)
            moved = attrs["JOINTS_0"][changed][attrs["WEIGHTS_0"][changed] > 0]
            assert set(moved) == {src.joints.index("head")}
            cloth = src.material(label)
            for t in ("normalTexture", "occlusionTexture", "baseColorTexture", "metallicRoughnessTexture"):
                a = (material if t in material else material["pbrMetallicRoughness"])[t]["index"]
                b = (cloth if t in cloth else cloth["pbrMetallicRoughness"])[t]["index"]
                assert model.texture(a) == src.texture(b)
            # The old inverted pole must retain no collapsed triangles.
            tri = data["POSITION"][faces]
            areas = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
            assert areas.min() > 1.e-10 and len(np.unique(faces)) == len(data["POSITION"])
            gaps = clearance(src, data["POSITION"], faces)
            assert min(gaps.values()) > 1., gaps
            results["wrap_projected_gaps_mm"] = gaps
        elif label == "Skin":
            from finish import sharpen
            old = attrs["POSITION"].copy()
            sharpen(attrs, triangles)
            delta = np.linalg.norm(attrs["POSITION"] - old, axis=1) * 1000
            assert 2. < delta.max() < 4. and np.count_nonzero(delta) < .42*len(delta)
            # Keep every eyelid, the scarf seam, braid and the neck anchored.
            x, y, z = (old*100.).T
            lid = (abs(abs(x)-3.36) < 1.8) & (abs(y-159.4) < .81)
            assert not delta[lid | (y < 148.15) | (z < 7.6)].any()
            from Portraiture.portraits import sculpt
            first=attrs["POSITION"].copy()
            sculpt("eudokia",attrs,triangles)
            final=np.linalg.norm(attrs["POSITION"] - old, axis=1) * 1000.
            second=np.linalg.norm(attrs["POSITION"] - first, axis=1) * 1000.
            inner=lid & (abs(y-159.4)<.7)
            assert not final[inner | (y < 148.15) | (z < 7.6)].any()
            assert second[lid].max() < .06 and second.max() < 2.2 and final.max() < 5.1
            from Portraiture.Profile.locks import expression
            prior=attrs["POSITION"].copy()
            expression(attrs,triangles)
            mouth=np.linalg.norm(attrs["POSITION"]-prior,axis=1)*1000.
            mx,my,mz=prior.T
            assert not mouth[(my>1.553) | (my<1.497) | (abs(mx)>.041) | (mz<.128)].any()
            assert 1.9 < mouth.max() < 2.1
            final=np.linalg.norm(attrs["POSITION"]-old,axis=1)*1000.
            assert final.max()<5.1
            results["mouth_relief_mm"]=round(float(mouth.max()),3)
            assert material["normalTexture"]["scale"] == .81
            results["max_face_shift_mm"] = round(float(final.max()), 3)
            results["outer_orbit_shift_mm"] = round(float(second[lid].max()), 4)
        elif label == "Hair":
            from Portraiture.portraits import clear_roots
            original = attrs["POSITION"].copy()
            clear_roots(attrs, triangles)
            shifted = np.any(original != attrs["POSITION"], axis=1)
            assert not shifted[original[:,1] < 1.582].any()
            assert not shifted[original[:,2] < .089].any()
            results["concealed_roots"] = int(shifted.sum())
            from Portraiture.Profile.locks import archer
            proof={}
            triangles=archer(src,Output("eudokia",src),attrs,triangles,src.material("Hair"),proof)
            attrs["COLOR_0"]=np.rint(attrs["COLOR_0"].clip(0.,1.)*255.).astype("f")/255.
            lock=proof["locks"]
            assert lock["original_core_vertices"]==3242 and lock["braid_ribbons"]>=36
            assert lock["temple_locks"]==18 and proof["loose"]["swept"]==5
            results["groom"]=dict(**lock,**proof["loose"])
            pbr=material["pbrMetallicRoughness"]
            for index in [pbr["baseColorTexture"],pbr["metallicRoughnessTexture"],material["normalTexture"]]:
                assert model.pixels(index["index"]).shape==(1024,1024,3)
            scarf_mat=model.material("Eudokia_Madder")["pbrMetallicRoughness"]
            assert pbr["baseColorTexture"]!=scarf_mat["baseColorTexture"]
        elif label == "Groom":
            # Nine incomplete brow cards precede the real lashes in the donor.
            keep = np.arange(32, 592)
            assert np.array_equal(triangles[14:]-32, faces)
            assert len(faces)==280 and material["alphaMode"]=="MASK"
            attrs = {k:a[keep] for k,a in attrs.items()}
            triangles = triangles[14:]-32
            results["lash_quads"] = len(faces)//2
        else:
            pbr = material["pbrMetallicRoughness"]
            if label == "Cornea":
                film = FILM if hidden == ["Cornea"] else dict(FILM,baseColorFactor=[.052,.064,.076,.09])
                assert all(pbr[k] == v for k, v in film.items())
                assert material["alphaMode"] == "BLEND"
            else:
                assert label == "Chestnut" and pbr["roughnessFactor"] == .82
            for side, joint in ((-1, "globe_r"), (1, "globe_l")):
                ix = data["POSITION"][:, 0] * side > 0
                active = data["JOINTS_0"][ix][data["WEIGHTS_0"][ix] > 0]
                assert set(active) == {src.joints.index(joint)}
        assert np.array_equal(triangles, faces) and attrs.keys() == data.keys()
        for k in attrs:
            assert np.array_equal(attrs[k], data[k]), (label, k)
    return results


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--publish", action="store_true")
    parser.add_argument("--eyes-only", action="store_true", help="Keep the original scarf for a comparison")
    args = parser.parse_args()
    make_archer(args.publish, not args.eyes_only)
