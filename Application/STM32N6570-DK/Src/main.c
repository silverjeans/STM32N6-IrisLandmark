 /**
 ******************************************************************************
 * @file    main.c
 * @author  GPM Application Team
 * @brief   Iris Landmark detection on STM32N6 NPU (MediaPipe Iris 128x128)
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2023 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
#include <string.h>
#include <unistd.h>

#include "cmw_camera.h"
#include "stm32n6570_discovery_bus.h"
#include "stm32n6570_discovery_lcd.h"
#include "stm32n6570_discovery_xspi.h"
#include "stm32n6570_discovery.h"
#include "stm32_lcd.h"
#include "app_fuseprogramming.h"
#include "stm32_lcd_ex.h"
#include "stai.h"
#include "stai_network.h"
#include "app_camerapipeline.h"
#include "main.h"
#include <stdio.h>
#include "app_config.h"
#include "crop_img.h"
#include "stlogo.h"

#define LCD_FG_WIDTH  SCREEN_WIDTH
#define LCD_FG_HEIGHT SCREEN_HEIGHT
#define LCD_FG_FRAMEBUFFER_SIZE  (LCD_FG_WIDTH * LCD_FG_HEIGHT * 2)

#ifndef APP_GIT_SHA1_STRING
#define APP_GIT_SHA1_STRING "dev"
#endif
#ifndef APP_VERSION_STRING
#define APP_VERSION_STRING "unversioned"
#endif

typedef struct
{
  uint32_t X0;
  uint32_t Y0;
  uint32_t XSize;
  uint32_t YSize;
} Rectangle_TypeDef;

/* Lcd Background area */
Rectangle_TypeDef lcd_bg_area = {
#if ASPECT_RATIO_MODE == ASPECT_RATIO_CROP || ASPECT_RATIO_MODE == ASPECT_RATIO_FIT
  .X0 = (LCD_FG_WIDTH - LCD_FG_HEIGHT) / 2,
#else
  .X0 = 0,
#endif
  .Y0 = 0,
  .XSize = 0,
  .YSize = 0,
};

/* Lcd Foreground area */
Rectangle_TypeDef lcd_fg_area = {
  .X0 = 0,
  .Y0 = 0,
  .XSize = LCD_FG_WIDTH,
  .YSize = LCD_FG_HEIGHT,
};

UART_HandleTypeDef huart1;
volatile int32_t cameraFrameReceived;
stai_ptr nn_in;
BSP_LCD_LayerConfig_t LayerConfig = {0};

#define ALIGN_TO_16(value) (((value) + 15) & ~15)

/* Model input is float32 [0..1] 64x64 - DCMIPP captures 192x192 uint8, we crop+resize */
#define NN_INPUT_WIDTH   STAI_NETWORK_IN_1_WIDTH   /* 64 */
#define NN_INPUT_HEIGHT  STAI_NETWORK_IN_1_HEIGHT  /* 64 */
#define NN_INPUT_CH      STAI_NETWORK_IN_1_CHANNEL /* 3 */

/* Buffer for camera 192x192 uint8 output (DCMIPP writes here) */
__attribute__ ((section (".psram_bss")))
__attribute__ ((aligned (32)))
static uint8_t camera_nn_buffer[CAM_NN_WIDTH * CAM_NN_HEIGHT * 3];

/* Buffer for cropped+resized 64x64 uint8 (intermediate) */
static uint8_t crop_buffer[NN_INPUT_WIDTH * NN_INPUT_HEIGHT * NN_INPUT_CH];

/* for models not multiple of 16; needs a working buffer */
#if (NN_INPUT_WIDTH * NN_INPUT_CH) != ALIGN_TO_16(NN_INPUT_WIDTH * NN_INPUT_CH)
#define DCMIPP_OUT_NN_LEN (ALIGN_TO_16(NN_INPUT_WIDTH * NN_INPUT_CH) * NN_INPUT_HEIGHT)
#define DCMIPP_OUT_NN_BUFF_LEN (DCMIPP_OUT_NN_LEN + 32 - DCMIPP_OUT_NN_LEN%32)

__attribute__ ((aligned (32)))
uint8_t dcmipp_out_nn[DCMIPP_OUT_NN_BUFF_LEN];
#else
uint8_t *dcmipp_out_nn;
#endif

/* model */
STAI_NETWORK_CONTEXT_DECLARE(network_context, STAI_NETWORK_CONTEXT_SIZE)
/* Lcd Background Buffer */
__attribute__ ((section (".psram_bss")))
__attribute__ ((aligned (32)))
static uint8_t lcd_bg_buffer[800 * 480 * 2];
/* Lcd Foreground Buffer */
__attribute__ ((section (".psram_bss")))
__attribute__ ((aligned (32)))
static uint8_t lcd_fg_buffer[2][LCD_FG_WIDTH * LCD_FG_HEIGHT * 2];
static int lcd_fg_buffer_rd_idx;

static void SystemClock_Config(void);
static void CONSOLE_Config(void);
static void NPURam_enable(void);
static void NPUCache_config(void);
static void LCD_init(void);
static void Security_Config(void);
static void set_clk_sleep_mode(void);
static void IAC_Config(void);
static void Display_WelcomeScreen(void);
static void Hardware_init(void);
static void Run_Inference(stai_network *network_instance);
static void NeuralNetwork_init(uint32_t *nn_in_length, stai_ptr *nn_out, stai_size *number_output, int32_t nn_out_len[]);
static void Display_IrisLandmarks(float *iris_pts, float *eye_pts, uint32_t inference_ms);
static void Convert_uint8_to_float32_normalized(const uint8_t *src, float *dst, uint32_t count);
static void CenterCrop_and_Resize(const uint8_t *src, uint32_t src_w, uint32_t src_h,
                                   uint8_t *dst, uint32_t dst_w, uint32_t dst_h, float crop_ratio);


/**
  * @brief  Main program
  * @param  None
  * @retval None
  */
int main(void)
{
  Hardware_init();

  /*** App header *************************************************************/
  printf("========================================\n");
  printf("IrisLandmark-STM32N6 %s (%s)\n", APP_VERSION_STRING, APP_GIT_SHA1_STRING);
  printf("Build date & time: %s %s\n", __DATE__, __TIME__);
  #if defined(__GNUC__)
  printf("Compiler: GCC %d.%d.%d\n", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
#elif defined(__ICCARM__)
  printf("Compiler: IAR EWARM %d.%d.%d\n", __VER__ / 1000000, (__VER__ / 1000) % 1000 ,__VER__ % 1000);
#else
  printf("Compiler: Unknown\n");
#endif
  printf("HAL: %lu.%lu.%lu\n", __STM32N6xx_HAL_VERSION_MAIN, __STM32N6xx_HAL_VERSION_SUB1, __STM32N6xx_HAL_VERSION_SUB2);
  printf("STEdgeAI Tools: %d.%d.%d\n", STAI_TOOLS_VERSION_MAJOR, STAI_TOOLS_VERSION_MINOR, STAI_TOOLS_VERSION_MICRO);
  printf("NN model: %s\n", STAI_NETWORK_ORIGIN_MODEL_NAME);
  printf("NN input: %dx%dx%d (float32, normalized 0..1)\n", NN_INPUT_WIDTH, NN_INPUT_HEIGHT, NN_INPUT_CH);
  printf("========================================\n");

  /*** NN Init ****************************************************************/
  uint32_t pitch_nn = 0;
  uint32_t nn_in_len = 0;
  stai_size number_output = 0;
  stai_ptr nn_out[STAI_NETWORK_OUT_NUM] = {0};
  int32_t nn_out_len[STAI_NETWORK_OUT_NUM] = {0};

  NeuralNetwork_init(&nn_in_len, nn_out, &number_output, nn_out_len);

  printf("NN outputs: %d\n", (int)number_output);
  for (int i = 0; i < (int)number_output; i++)
  {
    printf("  Output[%d]: %d bytes\n", i, nn_out_len[i]);
  }

  /*** Camera Init ************************************************************/
  CameraPipeline_Init(&lcd_bg_area.XSize, &lcd_bg_area.YSize, &pitch_nn);

  LCD_init();

  /* Start LCD Display camera pipe stream */
  CameraPipeline_DisplayPipe_Start(lcd_bg_buffer, CMW_MODE_CONTINUOUS);

  printf("Camera pipeline started. %dx%d capture -> center crop -> %dx%d -> Iris\n",
         CAM_NN_WIDTH, CAM_NN_HEIGHT, NN_INPUT_WIDTH, NN_INPUT_HEIGHT);

  /*** App Loop ***************************************************************/
  while (1)
  {
    CameraPipeline_IspUpdate();

    /* Capture 192x192 uint8 from camera */
    CameraPipeline_NNPipe_Start(camera_nn_buffer, CMW_MODE_SNAPSHOT);

    while (cameraFrameReceived == 0) {};
    cameraFrameReceived = 0;

    SCB_InvalidateDCache_by_Addr(camera_nn_buffer, sizeof(camera_nn_buffer));

    /* Center crop 192x192 -> 96x96 center region -> resize to 64x64 */
    CenterCrop_and_Resize(camera_nn_buffer, CAM_NN_WIDTH, CAM_NN_HEIGHT,
                          crop_buffer, NN_INPUT_WIDTH, NN_INPUT_HEIGHT, CROP_RATIO);

    /* Convert uint8 [0..255] -> float32 [0..1] */
    Convert_uint8_to_float32_normalized(crop_buffer, (float *)nn_in, NN_INPUT_WIDTH * NN_INPUT_HEIGHT * NN_INPUT_CH);
    SCB_CleanInvalidateDCache_by_Addr(nn_in, nn_in_len);

    uint32_t ts[2] = { 0 };
    ts[0] = HAL_GetTick();
    /* Run ATON inference */
    Run_Inference(network_context);
    ts[1] = HAL_GetTick();

    /* nn_out[0] = eye landmarks [1, 213] float32
     * nn_out[1] = iris landmarks [1, 15] float32 */
    float *eye_landmarks = (float *)nn_out[0];
    float *iris_landmarks = (float *)nn_out[1];

    /* Kalman filter for iris center to reduce jitter while keeping fast response */
    {
      /* Kalman state: [x, y, vx, vy] (position + velocity) */
      static float kf_x = 0, kf_y = 0;       /* estimated position */
      static float kf_vx = 0, kf_vy = 0;      /* estimated velocity */
      static float kf_px = 100, kf_py = 100;   /* position uncertainty */
      static float kf_pvx = 100, kf_pvy = 100; /* velocity uncertainty */
      static int kf_init = 0;

      float raw_x = iris_landmarks[IRIS_CENTER_INDEX * 3 + 0];
      float raw_y = iris_landmarks[IRIS_CENTER_INDEX * 3 + 1];

      /* Tuning parameters */
      float Q_pos = 0.1f;   /* process noise: position (작을수록 부드러움) */
      float Q_vel = 0.01f;  /* process noise: velocity */
      float R = 2.0f;       /* measurement noise (클수록 측정값 덜 신뢰) */

      if (!kf_init)
      {
        kf_x = raw_x; kf_y = raw_y;
        kf_vx = 0; kf_vy = 0;
        kf_init = 1;
      }

      /* Predict */
      kf_x += kf_vx;
      kf_y += kf_vy;
      kf_px += kf_pvx + Q_pos;
      kf_py += kf_pvy + Q_pos;
      kf_pvx += Q_vel;
      kf_pvy += Q_vel;

      /* Update (Kalman gain) */
      float kx = kf_px / (kf_px + R);
      float ky = kf_py / (kf_py + R);

      /* Velocity update (from position change) */
      kf_vx = kf_vx + 0.3f * ((raw_x - kf_x) - kf_vx);
      kf_vy = kf_vy + 0.3f * ((raw_y - kf_y) - kf_vy);

      /* Position update */
      kf_x += kx * (raw_x - kf_x);
      kf_y += ky * (raw_y - kf_y);
      kf_px *= (1.0f - kx);
      kf_py *= (1.0f - ky);

      /* Overwrite iris center with filtered value */
      static float filtered_iris[15];
      memcpy(filtered_iris, iris_landmarks, sizeof(filtered_iris));
      filtered_iris[IRIS_CENTER_INDEX * 3 + 0] = kf_x;
      filtered_iris[IRIS_CENTER_INDEX * 3 + 1] = kf_y;
      iris_landmarks = filtered_iris;
    }

    Display_IrisLandmarks(iris_landmarks, eye_landmarks, ts[1] - ts[0]);

    /* Discard nn_out to avoid Dcache evictions during next inference */
    for (int i = 0; i < (int)number_output; i++)
    {
      SCB_InvalidateDCache_by_Addr(nn_out[i], nn_out_len[i]);
    }
  }
}

/**
 * @brief Convert uint8 pixel data to normalized float32 for NPU input
 *        Maps [0..255] -> [0.0..1.0]
 */
static void Convert_uint8_to_float32_normalized(const uint8_t *src, float *dst, uint32_t count)
{
  const float scale = 1.0f / 255.0f;
  for (uint32_t i = 0; i < count; i++)
  {
    dst[i] = (float)src[i] * scale;
  }
}

/**
 * @brief Center crop + bilinear resize
 *        Crops center (crop_ratio) of src, then resizes to dst_w x dst_h
 *        Bilinear interpolation for smoother output than nearest-neighbor
 */
static void CenterCrop_and_Resize(const uint8_t *src, uint32_t src_w, uint32_t src_h,
                                   uint8_t *dst, uint32_t dst_w, uint32_t dst_h, float crop_ratio)
{
  /* Calculate crop region */
  uint32_t crop_w = (uint32_t)(src_w * crop_ratio);
  uint32_t crop_h = (uint32_t)(src_h * crop_ratio);
  uint32_t crop_x0 = (src_w - crop_w) / 2;
  uint32_t crop_y0 = (src_h - crop_h) / 2;

  /* Bilinear resize from crop region to dst */
  for (uint32_t dy = 0; dy < dst_h; dy++)
  {
    float src_yf = (float)dy * (float)(crop_h - 1) / (float)(dst_h - 1);
    uint32_t sy0 = (uint32_t)src_yf;
    uint32_t sy1 = (sy0 + 1 < crop_h) ? sy0 + 1 : sy0;
    float fy = src_yf - (float)sy0;

    for (uint32_t dx = 0; dx < dst_w; dx++)
    {
      float src_xf = (float)dx * (float)(crop_w - 1) / (float)(dst_w - 1);
      uint32_t sx0 = (uint32_t)src_xf;
      uint32_t sx1 = (sx0 + 1 < crop_w) ? sx0 + 1 : sx0;
      float fx = src_xf - (float)sx0;

      /* Four source pixel indices */
      uint32_t i00 = ((crop_y0 + sy0) * src_w + (crop_x0 + sx0)) * 3;
      uint32_t i10 = ((crop_y0 + sy0) * src_w + (crop_x0 + sx1)) * 3;
      uint32_t i01 = ((crop_y0 + sy1) * src_w + (crop_x0 + sx0)) * 3;
      uint32_t i11 = ((crop_y0 + sy1) * src_w + (crop_x0 + sx1)) * 3;

      uint32_t dst_idx = (dy * dst_w + dx) * 3;
      for (int ch = 0; ch < 3; ch++)
      {
        float val = (1-fx)*(1-fy)*src[i00+ch] + fx*(1-fy)*src[i10+ch]
                  + (1-fx)*fy*src[i01+ch] + fx*fy*src[i11+ch];
        dst[dst_idx + ch] = (uint8_t)(val + 0.5f);
      }
    }
  }
}

static void Hardware_init(void)
{
  /* Power on ICACHE */
  MEMSYSCTL->MSCR |= MEMSYSCTL_MSCR_ICACTIVE_Msk;

  /* Set back system and CPU clock source to HSI */
  __HAL_RCC_CPUCLK_CONFIG(RCC_CPUCLKSOURCE_HSI);
  __HAL_RCC_SYSCLK_CONFIG(RCC_SYSCLKSOURCE_HSI);

  HAL_Init();

  SCB_EnableICache();

#if defined(USE_DCACHE)
  /* Power on DCACHE */
  MEMSYSCTL->MSCR |= MEMSYSCTL_MSCR_DCACTIVE_Msk;
  SCB_EnableDCache();
#endif

  SystemClock_Config();

  CONSOLE_Config();

  NPURam_enable();

  Fuse_Programming();

  NPUCache_config();

  /*** External RAM and NOR Flash *********************************************/
  BSP_XSPI_RAM_Init(0);
  BSP_XSPI_RAM_EnableMemoryMappedMode(0);

  BSP_XSPI_NOR_Init_t NOR_Init;
  NOR_Init.InterfaceMode = BSP_XSPI_NOR_OPI_MODE;
  NOR_Init.TransferRate = BSP_XSPI_NOR_DTR_TRANSFER;
  BSP_XSPI_NOR_Init(0, &NOR_Init);
  BSP_XSPI_NOR_EnableMemoryMappedMode(0);

  /* Set all required IPs as secure privileged */
  Security_Config();

  IAC_Config();
  set_clk_sleep_mode();
}

static void Run_Inference(stai_network *network_instance) {
  stai_return_code ret;

  do {
    ret = stai_network_run(network_instance, STAI_MODE_ASYNC);
    if (ret == STAI_RUNNING_WFE)
      LL_ATON_OSAL_WFE();
  } while (ret == STAI_RUNNING_WFE || ret == STAI_RUNNING_NO_WFE);

  ret = stai_ext_network_new_inference(network_instance);
  assert(ret == STAI_SUCCESS);
}

static void NeuralNetwork_init(uint32_t *nn_in_length, stai_ptr *nn_out, stai_size *number_output, int32_t nn_out_len[])
{
  stai_network_info info;
  int ret;

  /* initialize runtime */
  ret = stai_runtime_init();
  assert(ret == STAI_SUCCESS);
  /* init model instance */
  ret = stai_network_init(network_context);
  assert(ret == STAI_SUCCESS);

  ret = stai_network_get_info(network_context, &info);
  assert(ret == STAI_SUCCESS);
  assert(info.n_inputs == 1);
  *number_output = STAI_NETWORK_OUT_NUM;

  /* Get the input buffer size & address */
  *nn_in_length = info.inputs[0].size_bytes;
  ret = stai_network_get_inputs(network_context, &nn_in, (stai_size *)&info.n_inputs);
  assert(ret == STAI_SUCCESS);

  /* Get the output buffers size & address */
  ret = stai_network_get_outputs(network_context, nn_out, number_output);
  assert(ret == STAI_SUCCESS);
  for (int i = 0; i < (int)*number_output; i++)
  {
    nn_out_len[i] = info.outputs[i].size_bytes;
  }
}

static void NPURam_enable(void)
{
  __HAL_RCC_NPU_CLK_ENABLE();
  __HAL_RCC_NPU_FORCE_RESET();
  __HAL_RCC_NPU_RELEASE_RESET();

  /* Enable NPU RAMs (4x448KB) */
  __HAL_RCC_AXISRAM3_MEM_CLK_ENABLE();
  __HAL_RCC_AXISRAM4_MEM_CLK_ENABLE();
  __HAL_RCC_AXISRAM5_MEM_CLK_ENABLE();
  __HAL_RCC_AXISRAM6_MEM_CLK_ENABLE();
  __HAL_RCC_RAMCFG_CLK_ENABLE();
  RAMCFG_HandleTypeDef hramcfg = {0};
  hramcfg.Instance =  RAMCFG_SRAM3_AXI;
  HAL_RAMCFG_EnableAXISRAM(&hramcfg);
  hramcfg.Instance =  RAMCFG_SRAM4_AXI;
  HAL_RAMCFG_EnableAXISRAM(&hramcfg);
  hramcfg.Instance =  RAMCFG_SRAM5_AXI;
  HAL_RAMCFG_EnableAXISRAM(&hramcfg);
  hramcfg.Instance =  RAMCFG_SRAM6_AXI;
  HAL_RAMCFG_EnableAXISRAM(&hramcfg);
}

static void set_clk_sleep_mode(void)
{
  /*** Enable sleep mode support during NPU inference *************************/
  __HAL_RCC_XSPI1_CLK_SLEEP_ENABLE();
  __HAL_RCC_XSPI2_CLK_SLEEP_ENABLE();
  __HAL_RCC_NPU_CLK_SLEEP_ENABLE();
  __HAL_RCC_CACHEAXI_CLK_SLEEP_ENABLE();
  __HAL_RCC_LTDC_CLK_SLEEP_ENABLE();
  __HAL_RCC_DMA2D_CLK_SLEEP_ENABLE();
  __HAL_RCC_DCMIPP_CLK_SLEEP_ENABLE();
  __HAL_RCC_CSI_CLK_SLEEP_ENABLE();

  __HAL_RCC_FLEXRAM_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM1_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM2_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM3_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM4_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM5_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM6_MEM_CLK_SLEEP_ENABLE();
}

static void NPUCache_config(void)
{
  npu_cache_enable();
}

static void Security_Config(void)
{
  __HAL_RCC_RIFSC_CLK_ENABLE();
  RIMC_MasterConfig_t RIMC_master = {0};
  RIMC_master.MasterCID = RIF_CID_1;
  RIMC_master.SecPriv = RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV;
  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_NPU, &RIMC_master);
  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_DMA2D, &RIMC_master);
  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_DCMIPP, &RIMC_master);
  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_LTDC1 , &RIMC_master);
  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_LTDC2 , &RIMC_master);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_NPU , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_DMA2D , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_CSI    , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_DCMIPP , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LTDC   , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LTDCL1 , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LTDCL2 , RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
}

static void IAC_Config(void)
{
  __HAL_RCC_IAC_CLK_ENABLE();
  __HAL_RCC_IAC_FORCE_RESET();
  __HAL_RCC_IAC_RELEASE_RESET();
}

void IAC_IRQHandler(void)
{
  while (1)
  {
  }
}

/**
 * @brief Display Iris landmarks on LCD overlay and print via UART
 *
 * Iris landmark coordinates are in pixel space of the NN input (128x128).
 * We normalize to [0..1] then scale to LCD background area.
 *
 * Output 2 (iris): 5 points x (x,y,z) = 15 floats
 *   [0] = iris center, [1] = top, [2] = right, [3] = bottom, [4] = left
 *
 * Output 1 (eye): 71 points x (x,y,z) = 213 floats
 */
static void Display_IrisLandmarks(float *iris_pts, float *eye_pts, uint32_t inference_ms)
{
  int ret;

  ret = HAL_LTDC_SetAddress_NoReload(&hlcd_ltdc, (uint32_t) lcd_fg_buffer[lcd_fg_buffer_rd_idx], LTDC_LAYER_2);
  assert(ret == HAL_OK);

  /* Clear foreground */
  UTIL_LCD_FillRect(lcd_fg_area.X0, lcd_fg_area.Y0, lcd_fg_area.XSize, lcd_fg_area.YSize, 0x00000000);

  /* Extract iris center (index 0) - coordinates are in 64x64 crop space */
  float iris_cx = iris_pts[IRIS_CENTER_INDEX * 3 + 0];
  float iris_cy = iris_pts[IRIS_CENTER_INDEX * 3 + 1];

  /* Map from 64x64 crop space → 192x192 camera space → [0..1] normalized
   * The crop region is center CROP_RATIO of 192x192
   * crop_offset = (1 - CROP_RATIO) / 2 = 0.25 (for CROP_RATIO=0.5)
   * norm = crop_offset + (iris / 64) * CROP_RATIO
   */
  float crop_offset = (1.0f - CROP_RATIO) / 2.0f;
  float norm_x = crop_offset + (iris_cx / (float)NN_INPUT_WIDTH) * CROP_RATIO;
  float norm_y = crop_offset + (iris_cy / (float)NN_INPUT_HEIGHT) * CROP_RATIO;

  /* Clamp */
  if (norm_x < 0.0f) norm_x = 0.0f;
  if (norm_x > 1.0f) norm_x = 1.0f;
  if (norm_y < 0.0f) norm_y = 0.0f;
  if (norm_y > 1.0f) norm_y = 1.0f;

  /* Map to LCD background area */
  uint32_t scr_x = (uint32_t)(norm_x * (float)lcd_bg_area.XSize) + lcd_bg_area.X0;
  uint32_t scr_y = (uint32_t)(norm_y * (float)lcd_bg_area.YSize) + lcd_bg_area.Y0;

  /* Draw crosshair at iris center */
  uint32_t cross_size = 15;
  uint32_t x_min = (scr_x > cross_size) ? (scr_x - cross_size) : 0;
  uint32_t x_max = (scr_x + cross_size < lcd_fg_area.XSize) ? (scr_x + cross_size) : lcd_fg_area.XSize - 1;
  uint32_t y_min = (scr_y > cross_size) ? (scr_y - cross_size) : 0;
  uint32_t y_max = (scr_y + cross_size < lcd_fg_area.YSize) ? (scr_y + cross_size) : lcd_fg_area.YSize - 1;

  /* Horizontal line */
  UTIL_LCD_DrawHLine(x_min, scr_y, x_max - x_min, UTIL_LCD_COLOR_GREEN);
  /* Vertical line */
  UTIL_LCD_DrawVLine(scr_x, y_min, y_max - y_min, UTIL_LCD_COLOR_GREEN);

  /* Draw iris contour (4 points: top, right, bottom, left) */
  for (int i = 1; i < IRIS_NUM_IRIS_LANDMARKS; i++)
  {
    float px = crop_offset + (iris_pts[i * 3 + 0] / (float)NN_INPUT_WIDTH) * CROP_RATIO;
    float py = crop_offset + (iris_pts[i * 3 + 1] / (float)NN_INPUT_HEIGHT) * CROP_RATIO;
    if (px < 0.0f) px = 0.0f; if (px > 1.0f) px = 1.0f;
    if (py < 0.0f) py = 0.0f; if (py > 1.0f) py = 1.0f;

    uint32_t sx = (uint32_t)(px * (float)lcd_bg_area.XSize) + lcd_bg_area.X0;
    uint32_t sy = (uint32_t)(py * (float)lcd_bg_area.YSize) + lcd_bg_area.Y0;

    /* Small dot for contour points */
    if (sx > 1 && sx < lcd_fg_area.XSize - 1 && sy > 1 && sy < lcd_fg_area.YSize - 1)
    {
      UTIL_LCD_FillRect(sx - 1, sy - 1, 3, 3, UTIL_LCD_COLOR_CYAN);
    }
  }

  /* Display text info */
  UTIL_LCD_SetBackColor(0x40000000);
  UTIL_LCDEx_PrintfAt(0, LINE(2), CENTER_MODE, "Iris: (%.1f, %.1f)", iris_cx, iris_cy);
  UTIL_LCDEx_PrintfAt(0, LINE(3), CENTER_MODE, "Norm: (%.3f, %.3f)", norm_x, norm_y);
  UTIL_LCDEx_PrintfAt(0, LINE(20), CENTER_MODE, "Inference: %ums", inference_ms);
  UTIL_LCD_SetBackColor(0);

  Display_WelcomeScreen();

  SCB_CleanDCache_by_Addr(lcd_fg_buffer[lcd_fg_buffer_rd_idx], LCD_FG_FRAMEBUFFER_SIZE);
  ret = HAL_LTDC_ReloadLayer(&hlcd_ltdc, LTDC_RELOAD_VERTICAL_BLANKING, LTDC_LAYER_2);
  assert(ret == HAL_OK);
  lcd_fg_buffer_rd_idx = 1 - lcd_fg_buffer_rd_idx;

  /* UART output: iris center coordinates */
  printf("IRIS: cx=%.2f cy=%.2f nx=%.4f ny=%.4f inf=%ums\n",
         iris_cx, iris_cy, norm_x, norm_y, inference_ms);
}

static void LCD_init(void)
{
  BSP_LCD_Init(0, LCD_ORIENTATION_LANDSCAPE);

  /* Preview layer Init */
  LayerConfig.X0          = lcd_bg_area.X0;
  LayerConfig.Y0          = lcd_bg_area.Y0;
  LayerConfig.X1          = lcd_bg_area.X0 + lcd_bg_area.XSize;
  LayerConfig.Y1          = lcd_bg_area.Y0 + lcd_bg_area.YSize;
  LayerConfig.PixelFormat = LCD_PIXEL_FORMAT_RGB565;
  LayerConfig.Address     = (uint32_t) lcd_bg_buffer;

  BSP_LCD_ConfigLayer(0, LTDC_LAYER_1, &LayerConfig);

  LayerConfig.X0 = lcd_fg_area.X0;
  LayerConfig.Y0 = lcd_fg_area.Y0;
  LayerConfig.X1 = lcd_fg_area.X0 + lcd_fg_area.XSize;
  LayerConfig.Y1 = lcd_fg_area.Y0 + lcd_fg_area.YSize;
  LayerConfig.PixelFormat = LCD_PIXEL_FORMAT_ARGB4444;
  LayerConfig.Address = (uint32_t) lcd_fg_buffer;

  BSP_LCD_ConfigLayer(0, LTDC_LAYER_2, &LayerConfig);
  UTIL_LCD_SetFuncDriver(&LCD_Driver);
  UTIL_LCD_SetLayer(LTDC_LAYER_2);
  UTIL_LCD_Clear(0x00000000);
  UTIL_LCD_SetFont(&Font20);
  UTIL_LCD_SetTextColor(UTIL_LCD_COLOR_WHITE);
}

/**
 * @brief Displays a Welcome screen
 */
static void Display_WelcomeScreen(void)
{
  static uint32_t t0 = 0;
  if (t0 == 0)
    t0 = HAL_GetTick();

  if (HAL_GetTick() - t0 < 4000)
  {
    /* Draw logo */
    UTIL_LCD_FillRGBRect(300, 100, (uint8_t *) stlogo, 200, 107);

    /* Display welcome message */
    UTIL_LCD_SetBackColor(0x40000000);
    UTIL_LCDEx_PrintfAt(0, LINE(16), CENTER_MODE, "Iris Landmark Detection");
    UTIL_LCDEx_PrintfAt(0, LINE(17), CENTER_MODE, WELCOME_MSG_1);
    UTIL_LCDEx_PrintfAt(0, LINE(18), CENTER_MODE, WELCOME_MSG_2);
    UTIL_LCD_SetBackColor(0);
  }
}

/**
  * @brief  DCMIPP Clock Config for DCMIPP.
  * @param  hdcmipp  DCMIPP Handle
  *         Being __weak it can be overwritten by the application
  * @retval HAL_status
  */
HAL_StatusTypeDef MX_DCMIPP_ClockConfig(DCMIPP_HandleTypeDef *hdcmipp)
{
  RCC_PeriphCLKInitTypeDef RCC_PeriphCLKInitStruct = {0};
  HAL_StatusTypeDef ret = HAL_OK;

  RCC_PeriphCLKInitStruct.PeriphClockSelection = RCC_PERIPHCLK_DCMIPP;
  RCC_PeriphCLKInitStruct.DcmippClockSelection = RCC_DCMIPPCLKSOURCE_IC17;
  RCC_PeriphCLKInitStruct.ICSelection[RCC_IC17].ClockSelection = RCC_ICCLKSOURCE_PLL2;
  RCC_PeriphCLKInitStruct.ICSelection[RCC_IC17].ClockDivider = 3;
  ret = HAL_RCCEx_PeriphCLKConfig(&RCC_PeriphCLKInitStruct);
  if (ret)
  {
    return ret;
  }

  RCC_PeriphCLKInitStruct.PeriphClockSelection = RCC_PERIPHCLK_CSI;
  RCC_PeriphCLKInitStruct.ICSelection[RCC_IC18].ClockSelection = RCC_ICCLKSOURCE_PLL1;
  RCC_PeriphCLKInitStruct.ICSelection[RCC_IC18].ClockDivider = 40;
  ret = HAL_RCCEx_PeriphCLKConfig(&RCC_PeriphCLKInitStruct);
  if (ret)
  {
    return ret;
  }

  return ret;
}

static void SystemClock_Config(void)
{
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_PeriphCLKInitTypeDef RCC_PeriphCLKInitStruct = {0};

  /* Ensure VDDCORE=0.9V before increasing the system frequency */
  BSP_SMPS_Init(SMPS_VOLTAGE_OVERDRIVE);

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_NONE;

  /* PLL1 = 64 x 25 / 2 = 800MHz */
  RCC_OscInitStruct.PLL1.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL1.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL1.PLLM = 2;
  RCC_OscInitStruct.PLL1.PLLN = 25;
  RCC_OscInitStruct.PLL1.PLLFractional = 0;
  RCC_OscInitStruct.PLL1.PLLP1 = 1;
  RCC_OscInitStruct.PLL1.PLLP2 = 1;

  /* PLL2 = 64 x 125 / 8 = 1000MHz */
  RCC_OscInitStruct.PLL2.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL2.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL2.PLLM = 8;
  RCC_OscInitStruct.PLL2.PLLFractional = 0;
  RCC_OscInitStruct.PLL2.PLLN = 125;
  RCC_OscInitStruct.PLL2.PLLP1 = 1;
  RCC_OscInitStruct.PLL2.PLLP2 = 1;

  /* PLL3 = (64 x 225 / 8) / (1 * 2) = 900MHz */
  RCC_OscInitStruct.PLL3.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL3.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL3.PLLM = 8;
  RCC_OscInitStruct.PLL3.PLLN = 225;
  RCC_OscInitStruct.PLL3.PLLFractional = 0;
  RCC_OscInitStruct.PLL3.PLLP1 = 1;
  RCC_OscInitStruct.PLL3.PLLP2 = 2;

  /* PLL4 = (64 x 225 / 8) / (6 * 6) = 50 MHz */
  RCC_OscInitStruct.PLL4.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL4.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL4.PLLM = 8;
  RCC_OscInitStruct.PLL4.PLLFractional = 0;
  RCC_OscInitStruct.PLL4.PLLN = 225;
  RCC_OscInitStruct.PLL4.PLLP1 = 6;
  RCC_OscInitStruct.PLL4.PLLP2 = 6;

  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    while(1);
  }

  RCC_ClkInitStruct.ClockType = (RCC_CLOCKTYPE_CPUCLK | RCC_CLOCKTYPE_SYSCLK |
                                 RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 |
                                 RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_PCLK4 |
                                 RCC_CLOCKTYPE_PCLK5);

  /* CPU CLock (sysa_ck) = ic1_ck = PLL1 output/ic1_divider = 800 MHz */
  RCC_ClkInitStruct.CPUCLKSource = RCC_CPUCLKSOURCE_IC1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_IC2_IC6_IC11;
  RCC_ClkInitStruct.IC1Selection.ClockSelection = RCC_ICCLKSOURCE_PLL1;
  RCC_ClkInitStruct.IC1Selection.ClockDivider = 1;

  /* AXI Clock (sysb_ck) = ic2_ck = PLL1 output/ic2_divider = 400 MHz */
  RCC_ClkInitStruct.IC2Selection.ClockSelection = RCC_ICCLKSOURCE_PLL1;
  RCC_ClkInitStruct.IC2Selection.ClockDivider = 2;

  /* NPU Clock (sysc_ck) = ic6_ck = PLL2 output/ic6_divider = 1000 MHz */
  RCC_ClkInitStruct.IC6Selection.ClockSelection = RCC_ICCLKSOURCE_PLL2;
  RCC_ClkInitStruct.IC6Selection.ClockDivider = 1;

  /* AXISRAM3/4/5/6 Clock (sysd_ck) = ic11_ck = PLL3 output/ic11_divider = 900 MHz */
  RCC_ClkInitStruct.IC11Selection.ClockSelection = RCC_ICCLKSOURCE_PLL3;
  RCC_ClkInitStruct.IC11Selection.ClockDivider = 1;

  /* HCLK = sysb_ck / HCLK divider = 200 MHz */
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV2;

  /* PCLKx = HCLK / PCLKx divider = 200 MHz */
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV1;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV1;
  RCC_ClkInitStruct.APB5CLKDivider = RCC_APB5_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct) != HAL_OK)
  {
    while(1);
  }

  RCC_PeriphCLKInitStruct.PeriphClockSelection = 0;

  /* XSPI1 kernel clock (ck_ker_xspi1) = HCLK = 200MHz */
  RCC_PeriphCLKInitStruct.PeriphClockSelection |= RCC_PERIPHCLK_XSPI1;
  RCC_PeriphCLKInitStruct.Xspi1ClockSelection = RCC_XSPI1CLKSOURCE_HCLK;

  /* XSPI2 kernel clock (ck_ker_xspi1) = HCLK =  200MHz */
  RCC_PeriphCLKInitStruct.PeriphClockSelection |= RCC_PERIPHCLK_XSPI2;
  RCC_PeriphCLKInitStruct.Xspi2ClockSelection = RCC_XSPI2CLKSOURCE_HCLK;

  if (HAL_RCCEx_PeriphCLKConfig(&RCC_PeriphCLKInitStruct) != HAL_OK)
  {
    while (1);
  }
}

static void CONSOLE_Config()
{
  GPIO_InitTypeDef gpio_init;

  __HAL_RCC_USART1_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();

 /* DISCO & NUCLEO USART1 (PE5/PE6) */
  gpio_init.Mode      = GPIO_MODE_AF_PP;
  gpio_init.Pull      = GPIO_PULLUP;
  gpio_init.Speed     = GPIO_SPEED_FREQ_HIGH;
  gpio_init.Pin       = GPIO_PIN_5 | GPIO_PIN_6;
  gpio_init.Alternate = GPIO_AF7_USART1;
  HAL_GPIO_Init(GPIOE, &gpio_init);

  huart1.Instance          = USART1;
  huart1.Init.BaudRate     = 115200;
  huart1.Init.Mode         = UART_MODE_TX_RX;
  huart1.Init.Parity       = UART_PARITY_NONE;
  huart1.Init.WordLength   = UART_WORDLENGTH_8B;
  huart1.Init.StopBits     = UART_STOPBITS_1;
  huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_8;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    while (1);
  }
}

int _write(int file, char *ptr, int len)
{
  HAL_StatusTypeDef status;

  if ((file != STDOUT_FILENO) && (file != STDERR_FILENO)) {
      errno = EBADF;
      return -1;
  }

  status = HAL_UART_Transmit(&huart1, (uint8_t*)ptr, len, ~0);

  return (status == HAL_OK ? len : 0);
}

void npu_cache_enable_clocks_and_reset(void)
{
  __HAL_RCC_CACHEAXIRAM_MEM_CLK_ENABLE();
  __HAL_RCC_CACHEAXI_CLK_ENABLE();
  __HAL_RCC_CACHEAXI_FORCE_RESET();
  __HAL_RCC_CACHEAXI_RELEASE_RESET();
}

void npu_cache_disable_clocks_and_reset(void)
{
  __HAL_RCC_CACHEAXIRAM_MEM_CLK_DISABLE();
  __HAL_RCC_CACHEAXI_CLK_DISABLE();
  __HAL_RCC_CACHEAXI_FORCE_RESET();
}

#ifdef  USE_FULL_ASSERT

/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t* file, uint32_t line)
{
  UNUSED(file);
  UNUSED(line);
  __BKPT(0);
  while (1)
  {
  }
}

#endif
