# ESP32-CAM Node Notes

## Calibration UI (`/calib`)

Manual TV corner calibration is served by the camera web server on port `81`:

- Open: `http://<esp32-cam-ip>:81/calib`
- Live preview source: `GET /jpg`
- Read state: `GET /calib/state`
- Save state: `POST /calib/state` with JSON body
- Reset state: `POST /calib/reset`

`/calib/state` format:

```json
{
  "frame_w": 640,
  "frame_h": 480,
  "corners": {
    "tl": {"x": 0.0, "y": 0.0},
    "tr": {"x": 1.0, "y": 0.0},
    "br": {"x": 1.0, "y": 1.0},
    "bl": {"x": 0.0, "y": 1.0}
  }
}
```

Coordinates are normalized in `[0..1]` and persisted in NVS (`Preferences`) namespace `calib`
with keys `tlx,tly,trx,try,brx,bry,blx,bly`.

## Module layout

- `src/node_cam/calib/CalibState.h/.cpp`
  - Calibration data model and NVS persistence.
  - Validation rules: reject NaN/Inf, clamp to `[0..1]`.
- `src/node_cam/calib/CalibRoutes.h/.cpp`
  - HTTP routes and JSON mapping.
  - Bridges requests to `CalibStore` without camera/UI logic coupling.
- `src/node_cam/calib/CalibPage.h`
  - PROGMEM HTML page with vanilla JS calibration UI.

