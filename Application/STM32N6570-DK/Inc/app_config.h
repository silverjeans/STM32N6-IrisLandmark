 /**
 ******************************************************************************
 * @file    app_config.h
 * @author  GPM Application Team
 *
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

#ifndef APP_CONFIG
#define APP_CONFIG

#include "arm_math.h"

#define USE_DCACHE

/*Defines: CMW_MIRRORFLIP_NONE; CMW_MIRRORFLIP_FLIP; CMW_MIRRORFLIP_MIRROR; CMW_MIRRORFLIP_FLIP_MIRROR;*/
#define CAMERA_FLIP CMW_MIRRORFLIP_NONE

#define ASPECT_RATIO_CROP       (1) /* Crop both pipes to nn input aspect ratio; Original aspect ratio kept */
#define ASPECT_RATIO_FIT        (2) /* Resize both pipe to NN input aspect ratio; Original aspect ratio not kept */
#define ASPECT_RATIO_FULLSCREEN (3) /* Resize camera image to NN input size and display a maximized image. See Doc/Build-Options.md#aspect-ratio-mode */
#define ASPECT_RATIO_MODE ASPECT_RATIO_CROP

/* Model Related Info */
#define POSTPROCESS_TYPE    POSTPROCESS_CUSTOM

#define COLOR_BGR (0)
#define COLOR_RGB (1)
#define COLOR_MODE    COLOR_RGB

/* Camera NN pipe capture size (larger than model input for center-crop) */
#define CAM_NN_WIDTH   (192)
#define CAM_NN_HEIGHT  (192)
/* Center crop ratio: crop center 60% of 192 = 115x115, then resize to 64x64 */
#define CROP_RATIO     (0.6f)

/* Iris Landmark Model Configuration */
/* Output 1: 213 floats = 71 landmarks x (x, y, z) - eye contour + eyebrow */
/* Output 2: 15 floats = 5 iris points x (x, y, z) - iris contour */
#define IRIS_NUM_EYE_LANDMARKS   (71)
#define IRIS_NUM_IRIS_LANDMARKS  (5)
#define IRIS_OUTPUT_1_SIZE       (213)  /* 71 * 3 */
#define IRIS_OUTPUT_2_SIZE       (15)   /* 5 * 3 */

/* Iris landmark indices (within the 5 iris points) */
/* Index 0 = iris center, 1-4 = iris contour (top, right, bottom, left) */
#define IRIS_CENTER_INDEX        (0)

/* Display */
#define WELCOME_MSG_1         "iris_landmark_64x64_int8.onnx"
#define WELCOME_MSG_2         "Iris Landmark - STM32N6 NPU"

#endif
