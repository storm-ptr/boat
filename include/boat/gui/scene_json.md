# Scene JSON

`scene_json.hpp` provides `read_scene_json(text)` and `write_scene_json(scene)`.
Both throw on invalid data; writing omits default values.
JSON stores the fields of `scene::view`, `group::source` and `theme::layer` inline.

| Object | Field | Default / requirement |
| --- | --- | --- |
| Scene | `children` | Empty ordered array of groups |
| Scene | `center` | `[longitude, latitude]` in degrees; `[0, 0]` |
| Scene | `resolution` | Metres per pixel; `9783.94` |
| Group | `address` | Required, nonempty |
| Group | `source_name` | Empty string |
| Group | `children` | Empty ordered array of themes and groups |
| Theme | `table_name`, `column_name` | Required, nonempty |
| Theme | `schema_name` | Empty string |
| Theme | `raster`, `hidden` | `false` |
| Theme | `color`, `width` | `#000000`, `1` pixel |
| Theme | `fill` | No fill |

Coordinates and resolution must be finite; resolution must be positive.
Colors are `#RRGGBB` or `#AARRGGBB` (alpha first); width `0` keeps the cosmetic
pen. Width must be finite and nonnegative.

A child with `address` is a group. Each theme uses its parent group's address.
Groups may nest up to 32 levels.

Known fields do not accept `null`. Unknown fields are ignored and lost on
subsequent writing.

Sources are not opened. Addresses are preserved verbatim; relative paths are
not resolved and source names are not generated.

```json
{
  "center": [12.4964, 41.9028],
  "resolution": 20,
  "children": [{
    "address": "rome.gpkg",
    "source_name": "Rome",
    "children": [
      {"table_name": "roads", "column_name": "geom", "color": "#FF8800", "width": 2},
      {"address": "imagery.tif"},
      {"table_name": "areas", "column_name": "geom", "fill": "#804080FF", "hidden": true}
    ]
  }]
}
```
