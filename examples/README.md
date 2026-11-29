# Examples

Consumer proofs: short, runnable demonstrations of how to use a contract from the outside. Each example names the invariant it demonstrates and is added when that contract ships (for example, authoring a catalog Part or a Device template).

## Using a sprite (ART-001)

```gdscript
var egg := Sprite2D.new()
egg.texture = PugoSprites.texture(PugoSprites.EGG)
```

The texture spans exactly the egg's silhouette; scale it from the simulation's physical size, never the other way round. See [docs/reference/assets.md](../docs/reference/assets.md).
