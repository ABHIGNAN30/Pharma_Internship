#pragma once

// Camera initialization and frame capture.

static bool initCamera() {

camera_config_t config{};

config.ledc_channel = LEDC_CHANNEL_0;

config.ledc_timer = LEDC_TIMER_0;

config.pin_d0 = Y2_GPIO_NUM;

config.pin_d1 = Y3_GPIO_NUM;

config.pin_d2 = Y4_GPIO_NUM;

config.pin_d3 = Y5_GPIO_NUM;

config.pin_d4 = Y6_GPIO_NUM;

config.pin_d5 = Y7_GPIO_NUM;

config.pin_d6 = Y8_GPIO_NUM;

config.pin_d7 = Y9_GPIO_NUM;

config.pin_xclk = XCLK_GPIO_NUM;

config.pin_pclk = PCLK_GPIO_NUM;

config.pin_vsync = VSYNC_GPIO_NUM;

config.pin_href = HREF_GPIO_NUM;

config.pin_sccb_sda = SIOD_GPIO_NUM;

config.pin_sccb_scl = SIOC_GPIO_NUM;

config.pin_pwdn = PWDN_GPIO_NUM;

config.pin_reset = RESET_GPIO_NUM;

config.xclk_freq_hz = 20000000;

config.pixel_format = PIXFORMAT_JPEG;

config.frame_size = CAMERA_FRAME_SIZE;

config.jpeg_quality = CAMERA_CAPTURE_JPEG_QUALITY;

config.fb_count = 2;

config.fb_location = CAMERA_FB_IN_PSRAM;

config.grab_mode = CAMERA_GRAB_LATEST;
config.jpeg_buffer_size = CAMERA_JPEG_BYTES;



esp_err_t err = esp_camera_init(&config);
if (err == ESP_ERR_NOT_SUPPORTED) {
  config.pixel_format = PIXFORMAT_RGB565;
  config.fb_count = 1;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  err = esp_camera_init(&config);
}

if (err != ESP_OK) { Serial.printf("[ERROR] Camera init failed: 0x%x\n", err); return false; }
Serial.printf("[CAMERA] %dx%d %s capture\n", IMG_W, IMG_H,
              config.pixel_format == PIXFORMAT_JPEG ? "JPEG" : "RGB565");



sensor_t* s = esp_camera_sensor_get();

if (s) {

s->set_ae_level(s, CAMERA_AE_LEVEL);

s->set_contrast(s, CAMERA_CONTRAST);

s->set_saturation(s, CAMERA_SATURATION);

s->set_whitebal(s, CAMERA_WHITE_BALANCE);

s->set_awb_gain(s, CAMERA_AWB_GAIN);

s->set_exposure_ctrl(s, CAMERA_AUTO_EXPOSURE);

s->set_aec2(s, CAMERA_AEC2);

s->set_hmirror(s, CAMERA_H_MIRROR);

// Apply vertical flip once the sensor is producing frames after a cold boot.
camera_fb_t* startupFrame = esp_camera_fb_get();
if (startupFrame) esp_camera_fb_return(startupFrame);

const int vflipResult = s->set_vflip(s, CAMERA_V_FLIP);
Serial.printf("[CAMERA] Startup V-Flip result: %d\n", vflipResult);
}

return true;

}



static bool captureRgb565(uint8_t* out) {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) return false;

  bool ok = false;
  if (fb->width == IMG_W && fb->height == IMG_H && fb->len > 0) {
    if (fb->format == PIXFORMAT_JPEG) {
      esp_jpeg_image_cfg_t decoder{};
      decoder.indata = fb->buf;
      decoder.indata_size = fb->len;
      decoder.outbuf = out;
      decoder.outbuf_size = FRAME_BYTES;
      decoder.out_format = JPEG_IMAGE_FORMAT_RGB565;
      decoder.out_scale = JPEG_IMAGE_SCALE_0;
      // Match the camera's high-byte-first RGB565 layout used by the detector and preview encoder.
      decoder.flags.swap_color_bytes = 1;

      esp_jpeg_image_output_t image{};
      ok = esp_jpeg_decode(&decoder, &image) == ESP_OK && image.width == IMG_W &&
           image.height == IMG_H && image.output_len == FRAME_BYTES;
    } else if (fb->format == PIXFORMAT_RGB565 && fb->len >= FRAME_BYTES) {
      memcpy(out, fb->buf, FRAME_BYTES);
      ok = true;
    }
  }

  g_frameJpegLen = 0;
  if (ok && g_frameJpeg && fb->format == PIXFORMAT_JPEG && fb->len <= CAMERA_JPEG_BYTES) {
    memcpy(g_frameJpeg, fb->buf, fb->len);
    g_frameJpegLen = fb->len;
  }
  esp_camera_fb_return(fb);
  return ok;
}
