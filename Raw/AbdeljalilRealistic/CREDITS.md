# Abdeljalil · sources and authorship

## Likeness and design

This is a new three-dimensional interpretation of the person in the project's existing portrait. The face, haircut, beard line, features and gray waistcoat follow the supplied reference. The source provides a single angle. The depth of the face, profile, ears, back of the head and body proportions are artistic estimates. The likeness was sculpted from visual references.

Two synthetic modelling guides were created with the built-in image generation tool. They informed the custom facial geometry and skin projection. The finished portraits, animated mesh, cloth, eyes, hair and city stage are rendered in three dimensions. The original portrait and intermediate guide files are excluded from the distribution. No game character, publisher logo, ripped game mesh or texture from a commercial title is included.

The CC0 statements below apply to the named inputs only. The package makes no representation about rights to a person's name, photograph or likeness.

## Asset inputs

- The human surface and anatomical deformation targets derive from the MakeHuman **hm08** data in [MPFB2 at revision 2323214](https://github.com/makehumancommunity/mpfb2/tree/232321450cb8f1090efb30dd70465c6749dc94d6/src/mpfb/data). The source asset headers credit Data Collection AB, Joel Palmius and Jonas Hauquier and identify the mesh as CC0. See the [MakeHuman model licensing notes](https://static.makehumancommunity.org/mpfb/faq/can_i_sell_models.html).
- The starting garment and shoe shapes, leather detail and dental geometry draw on **male_casualsuit01**, **shoes01** and **teeth_shape01** from the [MakeHuman system asset pack](https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html). The individual assets carry CC0 notices. The custom waistcoat, detailing, seams, pocket square, articulated cuffs, hair and beard geometry were built for this model.
- Additional skin colour and surface detail derive from Mindfront's **Aksel** skin in [MakeHuman Skins 02](https://static.makehumancommunity.org/assets/assetpacks/skins02.html), released under CC0.
- The named joint layout and the vehicle steering convention follow the existing Abdeljalil and Tideline projects. The pose calculations use the new model's joint positions and limb lengths.

## Production

Blender 5.3.1 was used for authoring, rigging, facial keys, FBX export and Cycles renders. The game-mesh motion study uses a separate OpenGL renderer and the exported FBX data read by [ufbx](https://github.com/ufbx/ufbx). The head groom uses Alembic Ogawa curves. Build tools, engine code and editor executables are excluded.
