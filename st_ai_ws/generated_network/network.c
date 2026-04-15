/**
  ******************************************************************************
  * @file    network.c
  * @author  AST Embedded Analytics Research Platform
  * @date    2026-04-14T10:51:48+0900
  * @brief   AI Tool Automatic Code Generator for Embedded NN computing
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  ******************************************************************************
  */

#include "ai_lite_inspect.h"
#include "ai_platform_interface.h"
#include "layers.h"
#include "core_convert.h"
#include "network.h"
#include "network_details.h"
#include "network_data.h"
#include "stai_events.h"

#include "ai_lite_inspect.h"

#include "lite_operators.h"
/*****************************************************************************/
#define STAI_INTERNAL_API_MAJOR               (1)
#define STAI_INTERNAL_API_MINOR               (0)
#define STAI_INTERNAL_API_MICRO               (0)

#define STAI_MAGIC                            (0xB1C00100)

/*****************************************************************************/
#define _STAI_CONCAT_ARG(a, b)     a ## b
#define STAI_CONCAT(a, b)         _STAI_CONCAT_ARG(a, b)

/*!  STAI_CAST SECTION                       *********************************/
#define STAI_CAST(type, expr) \
  ((type)(expr))


/*****************************************************************************/
#define STAI_SIZE(_size) \
  ((stai_size)(_size))

/*****************************************************************************/
#define STAI_INIT_BUFFER(_flags, _size, _address) \
  { \
    .size = (_size), \
    .address = (uintptr_t)(_address), \
    .flags = (_flags), \
  }

#define STAI_INIT_TENSOR(_name, _flags, _fmt, _size_bytes, _shape, _scale, _zeropoint) \
  { \
    .size_bytes = (_size_bytes), \
    .flags = (_flags), \
    .format = (stai_format)(_fmt), \
    .shape = STAI_PACK(_shape), \
    .scale = STAI_PACK(_scale), \
    .zeropoint = STAI_PACK(_zeropoint), \
    .name = (_name) \
  }

#define STAI_INIT_ARRAY(_size, _ptr) \
  { .size = STAI_SIZE(_size), .data = STAI_PACK(_ptr) }


#define STAI_CAST_ARRAY(_type, _size, _ptr) \
  { .size = STAI_SIZE(_size), .data = (_type)STAI_PACK(_ptr) }


#define STAI_DECLARE_ARRAY(_type, _size, ...) \
  { .size = STAI_SIZE(_size), .data = (_type[_size]) { STAI_PACK(__VA_ARGS__) } }


#define STAI_EMPTY_ARRAY() \
  { .size = 0, .data = NULL }


#define STAI_INIT_VERSION(_major, _minor, _micro) \
  { .major = (_major), .minor = (_minor), .micro = (_micro), .reserved = 0x0 }

/*****************************************************************************/
/**  Getters and setters  **/

#define STAI_GET_ARRAY_SIZE(nd_array) \
  (nd_array.size)


#define STAI_GET_ARRAY_ELEM(nd_array, pos) \
  (nd_array.data[(pos)])

#define _STAI_SET_ERROR(net_ctx, cond, value, exit) { \
  if (!(net_ctx)) { return STAI_ERROR_NETWORK_INVALID_CONTEXT_HANDLE; } \
  if (((uintptr_t)net_ctx) & (_STAI_CONTEXT_ALIGNMENT-1)) { return STAI_ERROR_NETWORK_INVALID_CONTEXT_ALIGNMENT; } \
  if (((value) >= STAI_ERROR_GENERIC) && (cond)) { \
    if ((net_ctx)->_return_code == STAI_SUCCESS) { \
      (net_ctx)->_return_code = (value); \
    } \
    return (exit); \
  } \
}

/*****************************************************************************/
/* TODO REMOVE THESE TWO MACROS */
#define STAI_EVENT_NODE_START_CB
#define STAI_EVENT_NODE_STOP_CB

#ifdef STAI_EVENT_NODE_START_CB
#ifndef _STAI_NETWORK_EVENT_NODE_START_CB
  #define _STAI_NETWORK_EVENT_NODE_START_CB(_node_id, _buffers_size, ...) \
  if (net_ctx->_callback) { \
    const stai_event_node_start_stop _start_event = { \
      .node_id=(_node_id), \
      .buffers={ \
        .size=(_buffers_size), \
        .data=(stai_ptr const*)(const stai_ptr[_buffers_size])STAI_PACK(__VA_ARGS__) \
      } \
    }; \
    net_ctx->_callback(net_ctx->_callback_cookie, STAI_EVENT_NODE_START, (const void*)&_start_event); \
  }
#endif
#else
  #define _STAI_NETWORK_EVENT_NODE_START_CB(_node_id, _buffers_size, ...) \
    do { /* _STAI_NETWORK_EVENT_NODE_START_CB() */ } while(0);
#endif      /* STAI_EVENT_NODE_START_CB */

#ifdef STAI_EVENT_NODE_STOP_CB
#ifndef _STAI_NETWORK_EVENT_NODE_STOP_CB
  #define _STAI_NETWORK_EVENT_NODE_STOP_CB(_node_id, _buffers_size, ...) \
  if (net_ctx->_callback) { \
    const stai_event_node_start_stop _stop_event = { \
      .node_id=(_node_id), \
      .buffers={ \
        .size=(_buffers_size), \
        .data=(stai_ptr const*)(stai_ptr[_buffers_size])STAI_PACK(__VA_ARGS__) \
      } \
    }; \
    net_ctx->_callback(net_ctx->_callback_cookie, STAI_EVENT_NODE_STOP, (const void*)&_stop_event); \
  }
#endif
#else
  #define _STAI_NETWORK_EVENT_NODE_STOP_CB(_node_id, _buffers_size, ...) \
    do { /* _STAI_NETWORK_EVENT_NODE_STOP_CB() */ } while(0);
#endif      /* STAI_EVENT_NODE_STOP_CB */


/*****************************************************************************/
#define _STAI_NETWORK_MODEL_SIGNATURE     "0x36fdf4021df8a3365224a576f3387cfd"
#define _STAI_NETWORK_DATETIME            "2026-04-14T10:51:48+0900"
#define _STAI_NETWORK_COMPILE_DATETIME    __DATE__ " " __TIME__

#define _STAI_CONTEXT_ALIGNMENT        STAI_NETWORK_CONTEXT_ALIGNMENT

/*****************************************************************************/
#define g_network_activations_1     (NULL)




#if defined(HAVE_NETWORK_INFO)
/*****************************************************************************/
static const stai_network_info g_network_info = {
  .model_signature = _STAI_NETWORK_MODEL_SIGNATURE,
  .c_compile_datetime = _STAI_NETWORK_COMPILE_DATETIME,
  .c_model_name = STAI_NETWORK_MODEL_NAME,
  .c_model_datetime = _STAI_NETWORK_DATETIME,
  .c_model_signature = 0x0,
  .runtime_version = STAI_INIT_VERSION(12, 0, 0),
  .tool_version = STAI_INIT_VERSION(4, 0, 0),
  .api_version = STAI_INIT_VERSION(1, 0, 0),
  .n_macc = STAI_NETWORK_MACC_NUM,
  .n_nodes = STAI_NETWORK_NODES_NUM,
  .flags = STAI_NETWORK_FLAGS,
  .n_inputs = STAI_NETWORK_IN_NUM,
  .n_outputs = STAI_NETWORK_OUT_NUM,
  .n_activations = STAI_NETWORK_ACTIVATIONS_NUM,
  .n_weights = STAI_NETWORK_WEIGHTS_NUM,
  .n_states = STAI_NETWORK_STATES_NUM,
  .inputs = (stai_tensor[STAI_NETWORK_IN_NUM]) {
    STAI_INIT_TENSOR(
      STAI_NETWORK_IN_1_NAME,
      STAI_NETWORK_IN_1_FLAGS,
      STAI_NETWORK_IN_1_FORMAT,
      STAI_NETWORK_IN_1_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 4, 1, 480, 480, 3),
      STAI_DECLARE_ARRAY(float, 1, 0.003921568859368563f),
      STAI_DECLARE_ARRAY(int16_t, 1, 0)),
    },
    .outputs = (stai_tensor[STAI_NETWORK_OUT_NUM]) {
    STAI_INIT_TENSOR(
      STAI_NETWORK_OUT_1_NAME,
      STAI_NETWORK_OUT_1_FLAGS,
      STAI_NETWORK_OUT_1_FORMAT,
      STAI_NETWORK_OUT_1_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 4, 1, 15, 15, 18),
      STAI_EMPTY_ARRAY(),
      STAI_EMPTY_ARRAY()),
    STAI_INIT_TENSOR(
      STAI_NETWORK_OUT_2_NAME,
      STAI_NETWORK_OUT_2_FLAGS,
      STAI_NETWORK_OUT_2_FORMAT,
      STAI_NETWORK_OUT_2_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 4, 1, 60, 60, 18),
      STAI_EMPTY_ARRAY(),
      STAI_EMPTY_ARRAY()),
    STAI_INIT_TENSOR(
      STAI_NETWORK_OUT_3_NAME,
      STAI_NETWORK_OUT_3_FLAGS,
      STAI_NETWORK_OUT_3_FORMAT,
      STAI_NETWORK_OUT_3_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 4, 1, 30, 30, 18),
      STAI_EMPTY_ARRAY(),
      STAI_EMPTY_ARRAY()),
    },
  .activations = (stai_tensor[STAI_NETWORK_ACTIVATIONS_NUM]) {
    STAI_INIT_TENSOR(
      (NULL),
      STAI_NETWORK_ACTIVATION_1_FLAGS,
      STAI_FORMAT_U8,
      STAI_NETWORK_ACTIVATION_1_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 1, 1036800),
      STAI_EMPTY_ARRAY(),
      STAI_EMPTY_ARRAY()),
    },
  .weights = (stai_tensor[STAI_NETWORK_WEIGHTS_NUM]) {
    STAI_INIT_TENSOR(
      (NULL),
      STAI_NETWORK_WEIGHT_1_FLAGS,
      STAI_FORMAT_U8,
      STAI_NETWORK_WEIGHT_1_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 1, 1175660),
      STAI_EMPTY_ARRAY(),
      STAI_EMPTY_ARRAY()),
    },

  .states = NULL
};
#endif

#define _STAI_CONTEXT_ACQUIRE(_net_ctx, _net_handle) \
  _stai_network_context* _net_ctx = (_stai_network_context*)(_net_handle); \
  STAI_ASSERT(_net_ctx != NULL) \
  _STAI_SET_ERROR(_net_ctx, _net_ctx->_magic != STAI_MAGIC, \
                  STAI_ERROR_NETWORK_INVALID_CONTEXT_HANDLE, _net_ctx->_return_code)


/*****************************************************************************/
static
void _stai_network_check(_stai_network_context* net_ctx)
{
  stai_size idx;

// Check activations status
  for (idx=0; idx<STAI_NETWORK_ACTIVATIONS_NUM; idx++) {
    if (net_ctx->_activations[idx] == NULL) break;
  }
  net_ctx->_flags |= (idx == STAI_NETWORK_ACTIVATIONS_NUM) ? STAI_FLAG_ACTIVATIONS : STAI_FLAG_NONE;
// Check inputs status
  for (idx=0; idx<STAI_NETWORK_IN_NUM; idx++) {
    if (net_ctx->_inputs[idx] == NULL) break;
  }
  net_ctx->_flags |= (idx == STAI_NETWORK_IN_NUM) ? STAI_FLAG_INPUTS : STAI_FLAG_NONE;

  // Check outputs status
  for (idx=0; idx<STAI_NETWORK_OUT_NUM; idx++) {
    if (net_ctx->_outputs[idx] == NULL) break;
  }
  net_ctx->_flags |= (idx == STAI_NETWORK_OUT_NUM) ? STAI_FLAG_OUTPUTS : STAI_FLAG_NONE;

// Check weights status
  for (idx=0; idx<STAI_NETWORK_WEIGHTS_NUM; idx++) {
    if (net_ctx->_weights[idx] == NULL) break;
  }
  net_ctx->_flags |= (idx == STAI_NETWORK_WEIGHTS_NUM) ? STAI_FLAG_WEIGHTS : STAI_FLAG_NONE;
STAI_PRINT("  [_stai_network_check] flags: 0x%08x\n", net_ctx->_flags)
}


/*****************************************************************************/
STAI_API_ENTRY
stai_return_code stai_network_init(
  stai_network* network)
{
  /* Memory where to store internal context is provided by applications as a raw byte buffer */
  _stai_network_context* net_ctx = (_stai_network_context*)(network);
  net_ctx->_return_code = STAI_SUCCESS;
  STAI_PRINT("[Entering Network Init] network(%p) context_size(%d)\n", net_ctx, (int32_t)sizeof(_stai_network_context))

  _STAI_SET_ERROR(net_ctx, STAI_NETWORK_CONTEXT_SIZE != sizeof(_stai_network_context),
                 STAI_ERROR_NETWORK_INVALID_CONTEXT_SIZE, net_ctx->_return_code)

  {
    const _stai_network_context _network_context = {
      ._magic = STAI_MAGIC,
      ._signature = STAI_NETWORK_MODEL_SIGNATURE,
      ._flags = STAI_NETWORK_FLAGS,
      ._return_code = STAI_SUCCESS,
      ._callback = NULL,
      ._callback_cookie = NULL,
      ._activations = {
      (stai_ptr)g_network_activations_1
      },
      ._weights = {
      (stai_ptr)g_network_weights_array
      },
      ._inputs = {
    NULL},
      ._outputs = {
    NULL,NULL,NULL},
    };

    // Deep copy of internal context to opaque buffer provided by app
    *net_ctx = _network_context;

    _stai_network_check(net_ctx);
  }

  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_deinit(
  stai_network* network)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  /*  Reset flags to initial state  */
  net_ctx->_flags = STAI_NETWORK_FLAGS;
  return net_ctx->_return_code;
}

/*****************************************************************************/



/* Int quant #0 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_18_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.07342687994241714f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #1 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(nl_18_nl_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.07342687994241714f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #2 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_5_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #3 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_8_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #4 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_9_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.04025563970208168f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #5 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_12_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #6 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_13_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.05151485279202461f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #7 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_16_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #8 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_17_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.07342687994241714f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #9 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_19_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.07342687994241714f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #10 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_60_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.12131952494382858f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #11 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(nl_60_nl_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.12131952494382858f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #12 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_23_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #13 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_26_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #14 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_27_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.043797705322504044f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #15 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_30_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #16 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_31_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.05240605026483536f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #17 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_34_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #18 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_35_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.07062482833862305f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #19 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_38_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #20 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_39_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0767885223031044f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #21 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_42_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #22 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_43_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.07937829941511154f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #23 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_46_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #24 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_47_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.07937829941511154f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #25 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_50_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #26 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_51_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.09374918043613434f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #27 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_54_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #28 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_55_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.10810770094394684f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #29 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_58_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #30 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_59_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.12131952494382858f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #31 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_61_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.12131952494382858f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #32 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_102_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.1252027153968811f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #33 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(nl_102_nl_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.1252027153968811f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #34 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_65_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #35 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_68_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #36 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_69_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.03418624773621559f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #37 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_72_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #38 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_73_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.043457992374897f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #39 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_76_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #40 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_77_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.05783332139253616f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #41 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_80_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #42 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_81_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.08136273920536041f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #43 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_84_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #44 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_85_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.08637408912181854f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #45 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_88_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #46 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_89_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.08637408912181854f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #47 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_92_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #48 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_93_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.08995189517736435f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #49 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_96_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #50 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_97_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.11131168156862259f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #51 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_100_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #52 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(eltwise_101_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.1252027153968811f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #53 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_103_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.1252027153968811f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #54 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_107_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #55 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(pool_110_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #56 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(pool_109_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #57 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(pool_108_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #58 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_111_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #59 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_123_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #60 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_122_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #61 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_124_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #62 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_126_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #63 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(resize_127_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #64 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_104_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #65 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_128_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #66 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_139_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #67 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_138_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #68 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_140_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #69 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_142_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #70 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(resize_143_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #71 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_62_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #72 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_144_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #73 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_155_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #74 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_154_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #75 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_156_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #76 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_173_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #77 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_174_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #78 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_185_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #79 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_184_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #80 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_186_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #81 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_203_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #82 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_204_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #83 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_215_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #84 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_214_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #85 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_216_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0235294122248888f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #86 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_223_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.12583895027637482f),
    AI_PACK_INTQ_ZP(65)))

/* Int quant #87 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_229_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.12583895027637482f),
    AI_PACK_INTQ_ZP(65)))

/* Int quant #88 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_228_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.12583895027637482f),
    AI_PACK_INTQ_ZP(65)))

/* Int quant #89 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_230_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.12583895027637482f),
    AI_PACK_INTQ_ZP(65)))

/* Int quant #90 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_193_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.3037444055080414f),
    AI_PACK_INTQ_ZP(100)))

/* Int quant #91 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_199_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.3037444055080414f),
    AI_PACK_INTQ_ZP(100)))

/* Int quant #92 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_198_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.3037444055080414f),
    AI_PACK_INTQ_ZP(100)))

/* Int quant #93 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_200_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.3037444055080414f),
    AI_PACK_INTQ_ZP(100)))

/* Int quant #94 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_163_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.17296898365020752f),
    AI_PACK_INTQ_ZP(83)))

/* Int quant #95 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_169_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.17296898365020752f),
    AI_PACK_INTQ_ZP(83)))

/* Int quant #96 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_168_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.17296898365020752f),
    AI_PACK_INTQ_ZP(83)))

/* Int quant #97 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(concat_170_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.17296898365020752f),
    AI_PACK_INTQ_ZP(83)))



/* Array#0 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_18_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#1 */
AI_ARRAY_OBJ_DECLARE(
  nl_18_nl_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#2 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_5_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#3 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_8_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#4 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_9_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#5 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_12_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#6 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_13_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#7 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_16_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#8 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_17_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#9 */
AI_ARRAY_OBJ_DECLARE(
  concat_19_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 460800, AI_STATIC)

/* Array#10 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_60_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#11 */
AI_ARRAY_OBJ_DECLARE(
  nl_60_nl_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#12 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_23_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#13 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_26_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#14 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_27_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#15 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_30_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#16 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_31_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#17 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_34_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#18 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_35_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#19 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_38_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#20 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_39_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#21 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_42_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#22 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_43_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#23 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_46_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#24 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_47_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#25 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_50_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#26 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_51_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#27 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_54_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#28 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_55_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#29 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_58_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#30 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_59_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#31 */
AI_ARRAY_OBJ_DECLARE(
  concat_61_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#32 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_102_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#33 */
AI_ARRAY_OBJ_DECLARE(
  nl_102_nl_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#34 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_65_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#35 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_68_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#36 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_69_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#37 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_72_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#38 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_73_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#39 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_76_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#40 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_77_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#41 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_80_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#42 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_81_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#43 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_84_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#44 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_85_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#45 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_88_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#46 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_89_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#47 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_92_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#48 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_93_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#49 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_96_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#50 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_97_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#51 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_100_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#52 */
AI_ARRAY_OBJ_DECLARE(
  eltwise_101_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#53 */
AI_ARRAY_OBJ_DECLARE(
  concat_103_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#54 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_107_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#55 */
AI_ARRAY_OBJ_DECLARE(
  pool_110_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#56 */
AI_ARRAY_OBJ_DECLARE(
  pool_109_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#57 */
AI_ARRAY_OBJ_DECLARE(
  pool_108_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#58 */
AI_ARRAY_OBJ_DECLARE(
  concat_111_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#59 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_123_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#60 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_122_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#61 */
AI_ARRAY_OBJ_DECLARE(
  concat_124_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#62 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_126_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#63 */
AI_ARRAY_OBJ_DECLARE(
  resize_127_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#64 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_104_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#65 */
AI_ARRAY_OBJ_DECLARE(
  concat_128_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#66 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_139_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#67 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_138_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#68 */
AI_ARRAY_OBJ_DECLARE(
  concat_140_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#69 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_142_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#70 */
AI_ARRAY_OBJ_DECLARE(
  resize_143_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#71 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_62_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#72 */
AI_ARRAY_OBJ_DECLARE(
  concat_144_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 460800, AI_STATIC)

/* Array#73 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_155_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#74 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_154_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#75 */
AI_ARRAY_OBJ_DECLARE(
  concat_156_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 230400, AI_STATIC)

/* Array#76 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_173_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#77 */
AI_ARRAY_OBJ_DECLARE(
  concat_174_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#78 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_185_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#79 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_184_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#80 */
AI_ARRAY_OBJ_DECLARE(
  concat_186_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 115200, AI_STATIC)

/* Array#81 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_203_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#82 */
AI_ARRAY_OBJ_DECLARE(
  concat_204_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#83 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_215_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#84 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_214_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 28800, AI_STATIC)

/* Array#85 */
AI_ARRAY_OBJ_DECLARE(
  concat_216_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 57600, AI_STATIC)

/* Array#86 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_223_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 675, AI_STATIC)

/* Array#87 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_229_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 2700, AI_STATIC)

/* Array#88 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_228_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 675, AI_STATIC)

/* Array#89 */
AI_ARRAY_OBJ_DECLARE(
  concat_230_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 4050, AI_STATIC)

/* Array#90 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_193_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 2700, AI_STATIC)

/* Array#91 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_199_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 10800, AI_STATIC)

/* Array#92 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_198_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 2700, AI_STATIC)

/* Array#93 */
AI_ARRAY_OBJ_DECLARE(
  concat_200_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 16200, AI_STATIC)

/* Array#94 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_163_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 10800, AI_STATIC)

/* Array#95 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_169_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 43200, AI_STATIC)

/* Array#96 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_168_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 10800, AI_STATIC)

/* Array#97 */
AI_ARRAY_OBJ_DECLARE(
  concat_170_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 64800, AI_STATIC)



/* Tensor #0 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_18_output, AI_STATIC,
  354, 0x1,
  AI_SHAPE_INIT(4, 1, 16, 120, 120), AI_STRIDE_INIT(4, 1, 1, 16, 1920),
  1, &conv2d_18_output_array, &conv2d_18_output_array_intq)

/* Tensor #1 */
AI_TENSOR_OBJ_DECLARE(
  nl_18_nl_output, AI_STATIC,
  841, 0x1,
  AI_SHAPE_INIT(4, 1, 16, 120, 120), AI_STRIDE_INIT(4, 1, 1, 16, 1920),
  1, &nl_18_nl_output_array, &nl_18_nl_output_array_intq)

/* Tensor #2 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_5_output, AI_STATIC,
  665, 0x1,
  AI_SHAPE_INIT(4, 1, 16, 120, 120), AI_STRIDE_INIT(4, 1, 1, 16, 1920),
  1, &conv2d_5_output_array, &conv2d_5_output_array_intq)

/* Tensor #3 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_8_output, AI_STATIC,
  777, 0x1,
  AI_SHAPE_INIT(4, 1, 16, 120, 120), AI_STRIDE_INIT(4, 1, 1, 16, 1920),
  1, &conv2d_8_output_array, &conv2d_8_output_array_intq)

/* Tensor #4 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_9_output, AI_STATIC,
  839, 0x1,
  AI_SHAPE_INIT(4, 1, 16, 120, 120), AI_STRIDE_INIT(4, 1, 1, 16, 1920),
  1, &eltwise_9_output_array, &eltwise_9_output_array_intq)

/* Tensor #5 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_12_output, AI_STATIC,
  114, 0x1,
  AI_SHAPE_INIT(4, 1, 16, 120, 120), AI_STRIDE_INIT(4, 1, 1, 16, 1920),
  1, &conv2d_12_output_array, &conv2d_12_output_array_intq)

/* Tensor #6 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_13_output, AI_STATIC,
  820, 0x1,
  AI_SHAPE_INIT(4, 1, 16, 120, 120), AI_STRIDE_INIT(4, 1, 1, 16, 1920),
  1, &eltwise_13_output_array, &eltwise_13_output_array_intq)

/* Tensor #7 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_16_output, AI_STATIC,
  281, 0x1,
  AI_SHAPE_INIT(4, 1, 16, 120, 120), AI_STRIDE_INIT(4, 1, 1, 16, 1920),
  1, &conv2d_16_output_array, &conv2d_16_output_array_intq)

/* Tensor #8 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_17_output, AI_STATIC,
  821, 0x1,
  AI_SHAPE_INIT(4, 1, 16, 120, 120), AI_STRIDE_INIT(4, 1, 1, 16, 1920),
  1, &eltwise_17_output_array, &eltwise_17_output_array_intq)

/* Tensor #9 */
AI_TENSOR_OBJ_DECLARE(
  concat_19_output, AI_STATIC,
  10, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 120, 120), AI_STRIDE_INIT(4, 1, 1, 32, 3840),
  1, &concat_19_output_array, &concat_19_output_array_intq)

/* Tensor #10 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_60_output, AI_STATIC,
  669, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_60_output_array, &conv2d_60_output_array_intq)

/* Tensor #11 */
AI_TENSOR_OBJ_DECLARE(
  nl_60_nl_output, AI_STATIC,
  842, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &nl_60_nl_output_array, &nl_60_nl_output_array_intq)

/* Tensor #12 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_23_output, AI_STATIC,
  530, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_23_output_array, &conv2d_23_output_array_intq)

/* Tensor #13 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_26_output, AI_STATIC,
  543, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_26_output_array, &conv2d_26_output_array_intq)

/* Tensor #14 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_27_output, AI_STATIC,
  822, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &eltwise_27_output_array, &eltwise_27_output_array_intq)

/* Tensor #15 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_30_output, AI_STATIC,
  561, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_30_output_array, &conv2d_30_output_array_intq)

/* Tensor #16 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_31_output, AI_STATIC,
  823, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &eltwise_31_output_array, &eltwise_31_output_array_intq)

/* Tensor #17 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_34_output, AI_STATIC,
  574, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_34_output_array, &conv2d_34_output_array_intq)

/* Tensor #18 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_35_output, AI_STATIC,
  824, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &eltwise_35_output_array, &eltwise_35_output_array_intq)

/* Tensor #19 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_38_output, AI_STATIC,
  587, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_38_output_array, &conv2d_38_output_array_intq)

/* Tensor #20 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_39_output, AI_STATIC,
  825, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &eltwise_39_output_array, &eltwise_39_output_array_intq)

/* Tensor #21 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_42_output, AI_STATIC,
  605, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_42_output_array, &conv2d_42_output_array_intq)

/* Tensor #22 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_43_output, AI_STATIC,
  826, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &eltwise_43_output_array, &eltwise_43_output_array_intq)

/* Tensor #23 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_46_output, AI_STATIC,
  618, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_46_output_array, &conv2d_46_output_array_intq)

/* Tensor #24 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_47_output, AI_STATIC,
  827, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &eltwise_47_output_array, &eltwise_47_output_array_intq)

/* Tensor #25 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_50_output, AI_STATIC,
  635, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_50_output_array, &conv2d_50_output_array_intq)

/* Tensor #26 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_51_output, AI_STATIC,
  828, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &eltwise_51_output_array, &eltwise_51_output_array_intq)

/* Tensor #27 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_54_output, AI_STATIC,
  648, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_54_output_array, &conv2d_54_output_array_intq)

/* Tensor #28 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_55_output, AI_STATIC,
  829, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &eltwise_55_output_array, &eltwise_55_output_array_intq)

/* Tensor #29 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_58_output, AI_STATIC,
  661, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_58_output_array, &conv2d_58_output_array_intq)

/* Tensor #30 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_59_output, AI_STATIC,
  830, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &eltwise_59_output_array, &eltwise_59_output_array_intq)

/* Tensor #31 */
AI_TENSOR_OBJ_DECLARE(
  concat_61_output, AI_STATIC,
  15, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 60, 60), AI_STRIDE_INIT(4, 1, 1, 64, 3840),
  1, &concat_61_output_array, &concat_61_output_array_intq)

/* Tensor #32 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_102_output, AI_STATIC,
  21, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_102_output_array, &conv2d_102_output_array_intq)

/* Tensor #33 */
AI_TENSOR_OBJ_DECLARE(
  nl_102_nl_output, AI_STATIC,
  840, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &nl_102_nl_output_array, &nl_102_nl_output_array_intq)

/* Tensor #34 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_65_output, AI_STATIC,
  686, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_65_output_array, &conv2d_65_output_array_intq)

/* Tensor #35 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_68_output, AI_STATIC,
  699, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_68_output_array, &conv2d_68_output_array_intq)

/* Tensor #36 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_69_output, AI_STATIC,
  831, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &eltwise_69_output_array, &eltwise_69_output_array_intq)

/* Tensor #37 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_72_output, AI_STATIC,
  716, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_72_output_array, &conv2d_72_output_array_intq)

/* Tensor #38 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_73_output, AI_STATIC,
  832, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &eltwise_73_output_array, &eltwise_73_output_array_intq)

/* Tensor #39 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_76_output, AI_STATIC,
  729, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_76_output_array, &conv2d_76_output_array_intq)

/* Tensor #40 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_77_output, AI_STATIC,
  833, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &eltwise_77_output_array, &eltwise_77_output_array_intq)

/* Tensor #41 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_80_output, AI_STATIC,
  747, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_80_output_array, &conv2d_80_output_array_intq)

/* Tensor #42 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_81_output, AI_STATIC,
  834, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &eltwise_81_output_array, &eltwise_81_output_array_intq)

/* Tensor #43 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_84_output, AI_STATIC,
  760, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_84_output_array, &conv2d_84_output_array_intq)

/* Tensor #44 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_85_output, AI_STATIC,
  835, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &eltwise_85_output_array, &eltwise_85_output_array_intq)

/* Tensor #45 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_88_output, AI_STATIC,
  773, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_88_output_array, &conv2d_88_output_array_intq)

/* Tensor #46 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_89_output, AI_STATIC,
  836, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &eltwise_89_output_array, &eltwise_89_output_array_intq)

/* Tensor #47 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_92_output, AI_STATIC,
  790, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_92_output_array, &conv2d_92_output_array_intq)

/* Tensor #48 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_93_output, AI_STATIC,
  837, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &eltwise_93_output_array, &eltwise_93_output_array_intq)

/* Tensor #49 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_96_output, AI_STATIC,
  803, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_96_output_array, &conv2d_96_output_array_intq)

/* Tensor #50 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_97_output, AI_STATIC,
  838, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &eltwise_97_output_array, &eltwise_97_output_array_intq)

/* Tensor #51 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_100_output, AI_STATIC,
  17, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_100_output_array, &conv2d_100_output_array_intq)

/* Tensor #52 */
AI_TENSOR_OBJ_DECLARE(
  eltwise_101_output, AI_STATIC,
  819, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &eltwise_101_output_array, &eltwise_101_output_array_intq)

/* Tensor #53 */
AI_TENSOR_OBJ_DECLARE(
  concat_103_output, AI_STATIC,
  0, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 30, 30), AI_STRIDE_INIT(4, 1, 1, 128, 3840),
  1, &concat_103_output_array, &concat_103_output_array_intq)

/* Tensor #54 */
AI_TENSOR_OBJ_DECLARE(
  concat_111_output, AI_STATIC,
  1, 0x1,
  AI_SHAPE_INIT(4, 1, 512, 15, 15), AI_STRIDE_INIT(4, 1, 1, 512, 7680),
  1, &concat_111_output_array, &concat_111_output_array_intq)

/* Tensor #55 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_107_output, AI_STATIC,
  38, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &conv2d_107_output_array, &conv2d_107_output_array_intq)

/* Tensor #56 */
AI_TENSOR_OBJ_DECLARE(
  pool_108_output, AI_STATIC,
  843, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &pool_108_output_array, &pool_108_output_array_intq)

/* Tensor #57 */
AI_TENSOR_OBJ_DECLARE(
  pool_109_output, AI_STATIC,
  844, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &pool_109_output_array, &pool_109_output_array_intq)

/* Tensor #58 */
AI_TENSOR_OBJ_DECLARE(
  pool_110_output, AI_STATIC,
  845, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &pool_110_output_array, &pool_110_output_array_intq)

/* Tensor #59 */
AI_TENSOR_OBJ_DECLARE(
  concat_124_output, AI_STATIC,
  2, 0x1,
  AI_SHAPE_INIT(4, 1, 256, 15, 15), AI_STRIDE_INIT(4, 1, 1, 256, 3840),
  1, &concat_124_output_array, &concat_124_output_array_intq)

/* Tensor #60 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_122_output, AI_STATIC,
  94, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &conv2d_122_output_array, &conv2d_122_output_array_intq)

/* Tensor #61 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_123_output, AI_STATIC,
  98, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &conv2d_123_output_array, &conv2d_123_output_array_intq)

/* Tensor #62 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_126_output, AI_STATIC,
  106, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &conv2d_126_output_array, &conv2d_126_output_array_intq)

/* Tensor #63 */
AI_TENSOR_OBJ_DECLARE(
  resize_127_output, AI_STATIC,
  846, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 30, 30), AI_STRIDE_INIT(4, 1, 1, 128, 3840),
  1, &resize_127_output_array, &resize_127_output_array_intq)

/* Tensor #64 */
AI_TENSOR_OBJ_DECLARE(
  concat_128_output, AI_STATIC,
  3, 0x1,
  AI_SHAPE_INIT(4, 1, 256, 30, 30), AI_STRIDE_INIT(4, 1, 1, 256, 7680),
  1, &concat_128_output_array, &concat_128_output_array_intq)

/* Tensor #65 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_104_output, AI_STATIC,
  25, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 30, 30), AI_STRIDE_INIT(4, 1, 1, 128, 3840),
  1, &conv2d_104_output_array, &conv2d_104_output_array_intq)

/* Tensor #66 */
AI_TENSOR_OBJ_DECLARE(
  concat_140_output, AI_STATIC,
  4, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 30, 30), AI_STRIDE_INIT(4, 1, 1, 128, 3840),
  1, &concat_140_output_array, &concat_140_output_array_intq)

/* Tensor #67 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_138_output, AI_STATIC,
  153, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_138_output_array, &conv2d_138_output_array_intq)

/* Tensor #68 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_139_output, AI_STATIC,
  157, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_139_output_array, &conv2d_139_output_array_intq)

/* Tensor #69 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_142_output, AI_STATIC,
  165, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_142_output_array, &conv2d_142_output_array_intq)

/* Tensor #70 */
AI_TENSOR_OBJ_DECLARE(
  resize_143_output, AI_STATIC,
  847, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 60, 60), AI_STRIDE_INIT(4, 1, 1, 64, 3840),
  1, &resize_143_output_array, &resize_143_output_array_intq)

/* Tensor #71 */
AI_TENSOR_OBJ_DECLARE(
  concat_144_output, AI_STATIC,
  5, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 60, 60), AI_STRIDE_INIT(4, 1, 1, 128, 7680),
  1, &concat_144_output_array, &concat_144_output_array_intq)

/* Tensor #72 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_62_output, AI_STATIC,
  673, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 60, 60), AI_STRIDE_INIT(4, 1, 1, 64, 3840),
  1, &conv2d_62_output_array, &conv2d_62_output_array_intq)

/* Tensor #73 */
AI_TENSOR_OBJ_DECLARE(
  concat_156_output, AI_STATIC,
  6, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 60, 60), AI_STRIDE_INIT(4, 1, 1, 64, 3840),
  1, &concat_156_output_array, &concat_156_output_array_intq)

/* Tensor #74 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_154_output, AI_STATIC,
  212, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_154_output_array, &conv2d_154_output_array_intq)

/* Tensor #75 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_155_output, AI_STATIC,
  216, 0x1,
  AI_SHAPE_INIT(4, 1, 32, 60, 60), AI_STRIDE_INIT(4, 1, 1, 32, 1920),
  1, &conv2d_155_output_array, &conv2d_155_output_array_intq)

/* Tensor #76 */
AI_TENSOR_OBJ_DECLARE(
  concat_174_output, AI_STATIC,
  8, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 30, 30), AI_STRIDE_INIT(4, 1, 1, 128, 3840),
  1, &concat_174_output_array, &concat_174_output_array_intq)

/* Tensor #77 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_173_output, AI_STATIC,
  290, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_173_output_array, &conv2d_173_output_array_intq)

/* Tensor #78 */
AI_TENSOR_OBJ_DECLARE(
  concat_186_output, AI_STATIC,
  9, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 30, 30), AI_STRIDE_INIT(4, 1, 1, 128, 3840),
  1, &concat_186_output_array, &concat_186_output_array_intq)

/* Tensor #79 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_184_output, AI_STATIC,
  333, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_184_output_array, &conv2d_184_output_array_intq)

/* Tensor #80 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_185_output, AI_STATIC,
  337, 0x1,
  AI_SHAPE_INIT(4, 1, 64, 30, 30), AI_STRIDE_INIT(4, 1, 1, 64, 1920),
  1, &conv2d_185_output_array, &conv2d_185_output_array_intq)

/* Tensor #81 */
AI_TENSOR_OBJ_DECLARE(
  concat_204_output, AI_STATIC,
  12, 0x1,
  AI_SHAPE_INIT(4, 1, 256, 15, 15), AI_STRIDE_INIT(4, 1, 1, 256, 3840),
  1, &concat_204_output_array, &concat_204_output_array_intq)

/* Tensor #82 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_203_output, AI_STATIC,
  410, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &conv2d_203_output_array, &conv2d_203_output_array_intq)

/* Tensor #83 */
AI_TENSOR_OBJ_DECLARE(
  concat_216_output, AI_STATIC,
  13, 0x1,
  AI_SHAPE_INIT(4, 1, 256, 15, 15), AI_STRIDE_INIT(4, 1, 1, 256, 3840),
  1, &concat_216_output_array, &concat_216_output_array_intq)

/* Tensor #84 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_214_output, AI_STATIC,
  457, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &conv2d_214_output_array, &conv2d_214_output_array_intq)

/* Tensor #85 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_215_output, AI_STATIC,
  461, 0x1,
  AI_SHAPE_INIT(4, 1, 128, 15, 15), AI_STRIDE_INIT(4, 1, 1, 128, 1920),
  1, &conv2d_215_output_array, &conv2d_215_output_array_intq)

/* Tensor #86 */
AI_TENSOR_OBJ_DECLARE(
  concat_230_output, AI_STATIC,
  14, 0x1,
  AI_SHAPE_INIT(4, 1, 18, 15, 15), AI_STRIDE_INIT(4, 1, 1, 18, 270),
  1, &concat_230_output_array, &concat_230_output_array_intq)

/* Tensor #87 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_223_output, AI_STATIC,
  496, 0x1,
  AI_SHAPE_INIT(4, 1, 3, 15, 15), AI_STRIDE_INIT(4, 1, 1, 3, 45),
  1, &conv2d_223_output_array, &conv2d_223_output_array_intq)

/* Tensor #88 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_228_output, AI_STATIC,
  518, 0x1,
  AI_SHAPE_INIT(4, 1, 3, 15, 15), AI_STRIDE_INIT(4, 1, 1, 3, 45),
  1, &conv2d_228_output_array, &conv2d_228_output_array_intq)

/* Tensor #89 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_229_output, AI_STATIC,
  522, 0x1,
  AI_SHAPE_INIT(4, 1, 12, 15, 15), AI_STRIDE_INIT(4, 1, 1, 12, 180),
  1, &conv2d_229_output_array, &conv2d_229_output_array_intq)

/* Tensor #90 */
AI_TENSOR_OBJ_DECLARE(
  concat_200_output, AI_STATIC,
  11, 0x1,
  AI_SHAPE_INIT(4, 1, 18, 30, 30), AI_STRIDE_INIT(4, 1, 1, 18, 540),
  1, &concat_200_output_array, &concat_200_output_array_intq)

/* Tensor #91 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_193_output, AI_STATIC,
  371, 0x1,
  AI_SHAPE_INIT(4, 1, 3, 30, 30), AI_STRIDE_INIT(4, 1, 1, 3, 90),
  1, &conv2d_193_output_array, &conv2d_193_output_array_intq)

/* Tensor #92 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_198_output, AI_STATIC,
  393, 0x1,
  AI_SHAPE_INIT(4, 1, 3, 30, 30), AI_STRIDE_INIT(4, 1, 1, 3, 90),
  1, &conv2d_198_output_array, &conv2d_198_output_array_intq)

/* Tensor #93 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_199_output, AI_STATIC,
  397, 0x1,
  AI_SHAPE_INIT(4, 1, 12, 30, 30), AI_STRIDE_INIT(4, 1, 1, 12, 360),
  1, &conv2d_199_output_array, &conv2d_199_output_array_intq)

/* Tensor #94 */
AI_TENSOR_OBJ_DECLARE(
  concat_170_output, AI_STATIC,
  7, 0x1,
  AI_SHAPE_INIT(4, 1, 18, 60, 60), AI_STRIDE_INIT(4, 1, 1, 18, 1080),
  1, &concat_170_output_array, &concat_170_output_array_intq)

/* Tensor #95 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_163_output, AI_STATIC,
  251, 0x1,
  AI_SHAPE_INIT(4, 1, 3, 60, 60), AI_STRIDE_INIT(4, 1, 1, 3, 180),
  1, &conv2d_163_output_array, &conv2d_163_output_array_intq)

/* Tensor #96 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_168_output, AI_STATIC,
  273, 0x1,
  AI_SHAPE_INIT(4, 1, 3, 60, 60), AI_STRIDE_INIT(4, 1, 1, 3, 180),
  1, &conv2d_168_output_array, &conv2d_168_output_array_intq)

/* Tensor #97 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_169_output, AI_STATIC,
  277, 0x1,
  AI_SHAPE_INIT(4, 1, 12, 60, 60), AI_STRIDE_INIT(4, 1, 1, 12, 720),
  1, &conv2d_169_output_array, &conv2d_169_output_array_intq)



AI_STATIC_CONST ai_i8 nl_18_nl_nl_params_data[] = { -128, -46 };
AI_ARRAY_OBJ_DECLARE(
    nl_18_nl_nl_params, AI_ARRAY_FORMAT_S8,
    nl_18_nl_nl_params_data, nl_18_nl_nl_params_data, 2, AI_STATIC_CONST)
AI_TENSOR_CHAIN_OBJ_DECLARE(
  nl_18_nl_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &conv2d_18_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &nl_18_nl_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  nl_18_nl_layer, 18,
  NL_TYPE, 0x0, NULL,
  nl, forward_clip_integer,
  &nl_18_nl_chain,
  NULL, &nl_18_nl_layer, AI_STATIC, 
  .nl_params = &nl_18_nl_nl_params, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_9_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_5_output, &conv2d_8_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_9_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_9_layer, 9,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_9_chain,
  NULL, &eltwise_9_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_13_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_9_output, &conv2d_12_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_13_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_13_layer, 13,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_13_chain,
  NULL, &eltwise_13_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_17_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_13_output, &conv2d_16_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_17_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_17_layer, 17,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_17_chain,
  NULL, &eltwise_17_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_19_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_17_output, &nl_18_nl_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_19_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_19_layer, 19,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_19_chain,
  NULL, &concat_19_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)


AI_STATIC_CONST ai_i8 nl_60_nl_nl_params_data[] = { -128, -79 };
AI_ARRAY_OBJ_DECLARE(
    nl_60_nl_nl_params, AI_ARRAY_FORMAT_S8,
    nl_60_nl_nl_params_data, nl_60_nl_nl_params_data, 2, AI_STATIC_CONST)
AI_TENSOR_CHAIN_OBJ_DECLARE(
  nl_60_nl_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &conv2d_60_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &nl_60_nl_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  nl_60_nl_layer, 60,
  NL_TYPE, 0x0, NULL,
  nl, forward_clip_integer,
  &nl_60_nl_chain,
  NULL, &nl_60_nl_layer, AI_STATIC, 
  .nl_params = &nl_60_nl_nl_params, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_27_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_23_output, &conv2d_26_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_27_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_27_layer, 27,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_27_chain,
  NULL, &eltwise_27_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_31_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_27_output, &conv2d_30_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_31_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_31_layer, 31,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_31_chain,
  NULL, &eltwise_31_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_35_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_31_output, &conv2d_34_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_35_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_35_layer, 35,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_35_chain,
  NULL, &eltwise_35_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_39_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_35_output, &conv2d_38_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_39_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_39_layer, 39,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_39_chain,
  NULL, &eltwise_39_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_43_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_39_output, &conv2d_42_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_43_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_43_layer, 43,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_43_chain,
  NULL, &eltwise_43_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_47_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_43_output, &conv2d_46_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_47_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_47_layer, 47,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_47_chain,
  NULL, &eltwise_47_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_51_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_47_output, &conv2d_50_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_51_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_51_layer, 51,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_51_chain,
  NULL, &eltwise_51_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_55_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_51_output, &conv2d_54_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_55_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_55_layer, 55,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_55_chain,
  NULL, &eltwise_55_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_59_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_55_output, &conv2d_58_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_59_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_59_layer, 59,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_59_chain,
  NULL, &eltwise_59_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_61_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_59_output, &nl_60_nl_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_61_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_61_layer, 61,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_61_chain,
  NULL, &concat_61_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)


AI_STATIC_CONST ai_i8 nl_102_nl_nl_params_data[] = { -128, -80 };
AI_ARRAY_OBJ_DECLARE(
    nl_102_nl_nl_params, AI_ARRAY_FORMAT_S8,
    nl_102_nl_nl_params_data, nl_102_nl_nl_params_data, 2, AI_STATIC_CONST)
AI_TENSOR_CHAIN_OBJ_DECLARE(
  nl_102_nl_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &conv2d_102_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &nl_102_nl_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  nl_102_nl_layer, 102,
  NL_TYPE, 0x0, NULL,
  nl, forward_clip_integer,
  &nl_102_nl_chain,
  NULL, &nl_102_nl_layer, AI_STATIC, 
  .nl_params = &nl_102_nl_nl_params, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_69_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_65_output, &conv2d_68_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_69_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_69_layer, 69,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_69_chain,
  NULL, &eltwise_69_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_73_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_69_output, &conv2d_72_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_73_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_73_layer, 73,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_73_chain,
  NULL, &eltwise_73_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_77_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_73_output, &conv2d_76_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_77_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_77_layer, 77,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_77_chain,
  NULL, &eltwise_77_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_81_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_77_output, &conv2d_80_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_81_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_81_layer, 81,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_81_chain,
  NULL, &eltwise_81_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_85_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_81_output, &conv2d_84_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_85_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_85_layer, 85,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_85_chain,
  NULL, &eltwise_85_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_89_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_85_output, &conv2d_88_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_89_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_89_layer, 89,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_89_chain,
  NULL, &eltwise_89_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_93_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_89_output, &conv2d_92_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_93_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_93_layer, 93,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_93_chain,
  NULL, &eltwise_93_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_97_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_93_output, &conv2d_96_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_97_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_97_layer, 97,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_97_chain,
  NULL, &eltwise_97_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  eltwise_101_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_97_output, &conv2d_100_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &eltwise_101_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  eltwise_101_layer, 101,
  ELTWISE_INTEGER_TYPE, 0x0, NULL,
  eltwise_integer, forward_eltwise_integer_INT8,
  &eltwise_101_chain,
  NULL, &eltwise_101_layer, AI_STATIC, 
  .operation = ai_sum_f32, 
  .buffer_operation = ai_sum_buffer_INT8, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_103_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &eltwise_101_output, &nl_102_nl_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_103_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_103_layer, 103,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_103_chain,
  NULL, &concat_103_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_111_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 4, &conv2d_107_output, &pool_108_output, &pool_109_output, &pool_110_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_111_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_111_layer, 111,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_111_chain,
  NULL, &concat_111_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_124_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_122_output, &conv2d_123_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_124_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_124_layer, 124,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_124_chain,
  NULL, &concat_124_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)


AI_STATIC_CONST ai_float resize_127_scales_data[] = { 2.0, 2.0, 1.0, 1.0 };
AI_ARRAY_OBJ_DECLARE(
    resize_127_scales, AI_ARRAY_FORMAT_FLOAT,
    resize_127_scales_data, resize_127_scales_data, 4, AI_STATIC_CONST)
AI_TENSOR_CHAIN_OBJ_DECLARE(
  resize_127_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &conv2d_126_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &resize_127_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  resize_127_layer, 127,
  UPSAMPLE_TYPE, 0x0, NULL,
  upsample, forward_upsample_nearest,
  &resize_127_chain,
  NULL, &resize_127_layer, AI_STATIC, 
  .scales = &resize_127_scales, 
  .center = false, 
  .mode = AI_UPSAMPLE_NEAREST, 
  .nearest_mode = AI_ROUND_FLOOR, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_128_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &resize_127_output, &conv2d_104_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_128_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_128_layer, 128,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_128_chain,
  NULL, &concat_128_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_140_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_138_output, &conv2d_139_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_140_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_140_layer, 140,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_140_chain,
  NULL, &concat_140_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)


AI_STATIC_CONST ai_float resize_143_scales_data[] = { 2.0, 2.0, 1.0, 1.0 };
AI_ARRAY_OBJ_DECLARE(
    resize_143_scales, AI_ARRAY_FORMAT_FLOAT,
    resize_143_scales_data, resize_143_scales_data, 4, AI_STATIC_CONST)
AI_TENSOR_CHAIN_OBJ_DECLARE(
  resize_143_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &conv2d_142_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &resize_143_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  resize_143_layer, 143,
  UPSAMPLE_TYPE, 0x0, NULL,
  upsample, forward_upsample_nearest,
  &resize_143_chain,
  NULL, &resize_143_layer, AI_STATIC, 
  .scales = &resize_143_scales, 
  .center = false, 
  .mode = AI_UPSAMPLE_NEAREST, 
  .nearest_mode = AI_ROUND_FLOOR, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_144_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &resize_143_output, &conv2d_62_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_144_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_144_layer, 144,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_144_chain,
  NULL, &concat_144_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_156_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_154_output, &conv2d_155_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_156_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_156_layer, 156,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_156_chain,
  NULL, &concat_156_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_174_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_173_output, &conv2d_142_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_174_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_174_layer, 174,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_174_chain,
  NULL, &concat_174_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_186_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_184_output, &conv2d_185_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_186_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_186_layer, 186,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_186_chain,
  NULL, &concat_186_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_204_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_203_output, &conv2d_126_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_204_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_204_layer, 204,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_204_chain,
  NULL, &concat_204_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_216_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 2, &conv2d_214_output, &conv2d_215_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_216_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_216_layer, 216,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_216_chain,
  NULL, &concat_216_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_230_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 3, &conv2d_229_output, &conv2d_228_output, &conv2d_223_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_230_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_230_layer, 230,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_230_chain,
  NULL, &concat_230_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_200_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 3, &conv2d_199_output, &conv2d_198_output, &conv2d_193_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_200_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_200_layer, 200,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_200_chain,
  NULL, &concat_200_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)

AI_TENSOR_CHAIN_OBJ_DECLARE(
  concat_170_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 3, &conv2d_169_output, &conv2d_168_output, &conv2d_163_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &concat_170_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  concat_170_layer, 170,
  CONCAT_TYPE, 0x0, NULL,
  concat, forward_concat,
  &concat_170_chain,
  NULL, &concat_170_layer, AI_STATIC, 
  .axis = AI_SHAPE_CHANNEL, 
)
/**  Hybrid layers declarations section  *************************************/
void forward_lite_clip_integer_nl_18_nl(_stai_network_context* net_ctx)
{
  conv2d_18_output_array.data = AI_PTR(net_ctx->_activations[0] + 128);
  conv2d_18_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 128);
  nl_18_nl_output_array.data = AI_PTR(net_ctx->_activations[0] + 691456);
  nl_18_nl_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 691456);
  _STAI_NETWORK_EVENT_NODE_START_CB(18, 1, { conv2d_18_output.data->data});
  forward_clip_integer(&nl_18_nl_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(18, 1, { nl_18_nl_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_9(_stai_network_context* net_ctx)
{
  conv2d_5_output_array.data = AI_PTR(net_ctx->_activations[0] + 128);
  conv2d_5_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 128);
  conv2d_8_output_array.data = AI_PTR(net_ctx->_activations[0] + 449472);
  conv2d_8_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 449472);
  eltwise_9_output_array.data = AI_PTR(net_ctx->_activations[0] + 128);
  eltwise_9_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 128);
  _STAI_NETWORK_EVENT_NODE_START_CB(9, 2, { conv2d_5_output.data->data,conv2d_8_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_9_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(9, 1, { eltwise_9_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_13(_stai_network_context* net_ctx)
{
  eltwise_9_output_array.data = AI_PTR(net_ctx->_activations[0] + 128);
  eltwise_9_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 128);
  conv2d_12_output_array.data = AI_PTR(net_ctx->_activations[0] + 449472);
  conv2d_12_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 449472);
  eltwise_13_output_array.data = AI_PTR(net_ctx->_activations[0] + 128);
  eltwise_13_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 128);
  _STAI_NETWORK_EVENT_NODE_START_CB(13, 2, { eltwise_9_output.data->data,conv2d_12_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_13_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(13, 1, { eltwise_13_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_17(_stai_network_context* net_ctx)
{
  eltwise_13_output_array.data = AI_PTR(net_ctx->_activations[0] + 128);
  eltwise_13_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 128);
  conv2d_16_output_array.data = AI_PTR(net_ctx->_activations[0] + 449472);
  conv2d_16_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 449472);
  eltwise_17_output_array.data = AI_PTR(net_ctx->_activations[0] + 128);
  eltwise_17_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 128);
  _STAI_NETWORK_EVENT_NODE_START_CB(17, 2, { eltwise_13_output.data->data,conv2d_16_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_17_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(17, 1, { eltwise_17_output.data->data});
}
void forward_lite_concat_concat_19(_stai_network_context* net_ctx)
{
  eltwise_17_output_array.data = AI_PTR(net_ctx->_activations[0] + 128);
  eltwise_17_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 128);
  nl_18_nl_output_array.data = AI_PTR(net_ctx->_activations[0] + 691456);
  nl_18_nl_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 691456);
  concat_19_output_array.data = AI_PTR(net_ctx->_activations[0] + 230528);
  concat_19_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 230528);
  _STAI_NETWORK_EVENT_NODE_START_CB(19, 2, { eltwise_17_output.data->data,nl_18_nl_output.data->data});
  forward_concat(&concat_19_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(19, 1, { concat_19_output.data->data});
}
void forward_lite_clip_integer_nl_60_nl(_stai_network_context* net_ctx)
{
  conv2d_60_output_array.data = AI_PTR(net_ctx->_activations[0] + 256);
  conv2d_60_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 256);
  nl_60_nl_output_array.data = AI_PTR(net_ctx->_activations[0] + 350320);
  nl_60_nl_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 350320);
  _STAI_NETWORK_EVENT_NODE_START_CB(60, 1, { conv2d_60_output.data->data});
  forward_clip_integer(&nl_60_nl_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(60, 1, { nl_60_nl_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_27(_stai_network_context* net_ctx)
{
  conv2d_23_output_array.data = AI_PTR(net_ctx->_activations[0] + 256);
  conv2d_23_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 256);
  conv2d_26_output_array.data = AI_PTR(net_ctx->_activations[0] + 465520);
  conv2d_26_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 465520);
  eltwise_27_output_array.data = AI_PTR(net_ctx->_activations[0] + 115456);
  eltwise_27_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 115456);
  _STAI_NETWORK_EVENT_NODE_START_CB(27, 2, { conv2d_23_output.data->data,conv2d_26_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_27_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(27, 1, { eltwise_27_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_31(_stai_network_context* net_ctx)
{
  eltwise_27_output_array.data = AI_PTR(net_ctx->_activations[0] + 115456);
  eltwise_27_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 115456);
  conv2d_30_output_array.data = AI_PTR(net_ctx->_activations[0] + 256);
  conv2d_30_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 256);
  eltwise_31_output_array.data = AI_PTR(net_ctx->_activations[0] + 230656);
  eltwise_31_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 230656);
  _STAI_NETWORK_EVENT_NODE_START_CB(31, 2, { eltwise_27_output.data->data,conv2d_30_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_31_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(31, 1, { eltwise_31_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_35(_stai_network_context* net_ctx)
{
  eltwise_31_output_array.data = AI_PTR(net_ctx->_activations[0] + 230656);
  eltwise_31_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 230656);
  conv2d_34_output_array.data = AI_PTR(net_ctx->_activations[0] + 465520);
  conv2d_34_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 465520);
  eltwise_35_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_35_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(35, 2, { eltwise_31_output.data->data,conv2d_34_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_35_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(35, 1, { eltwise_35_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_39(_stai_network_context* net_ctx)
{
  eltwise_35_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_35_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  conv2d_38_output_array.data = AI_PTR(net_ctx->_activations[0] + 235120);
  conv2d_38_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 235120);
  eltwise_39_output_array.data = AI_PTR(net_ctx->_activations[0] + 115200);
  eltwise_39_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 115200);
  _STAI_NETWORK_EVENT_NODE_START_CB(39, 2, { eltwise_35_output.data->data,conv2d_38_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_39_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(39, 1, { eltwise_39_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_43(_stai_network_context* net_ctx)
{
  eltwise_39_output_array.data = AI_PTR(net_ctx->_activations[0] + 115200);
  eltwise_39_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 115200);
  conv2d_42_output_array.data = AI_PTR(net_ctx->_activations[0] + 465520);
  conv2d_42_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 465520);
  eltwise_43_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_43_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(43, 2, { eltwise_39_output.data->data,conv2d_42_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_43_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(43, 1, { eltwise_43_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_47(_stai_network_context* net_ctx)
{
  eltwise_43_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_43_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  conv2d_46_output_array.data = AI_PTR(net_ctx->_activations[0] + 235120);
  conv2d_46_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 235120);
  eltwise_47_output_array.data = AI_PTR(net_ctx->_activations[0] + 115200);
  eltwise_47_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 115200);
  _STAI_NETWORK_EVENT_NODE_START_CB(47, 2, { eltwise_43_output.data->data,conv2d_46_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_47_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(47, 1, { eltwise_47_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_51(_stai_network_context* net_ctx)
{
  eltwise_47_output_array.data = AI_PTR(net_ctx->_activations[0] + 115200);
  eltwise_47_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 115200);
  conv2d_50_output_array.data = AI_PTR(net_ctx->_activations[0] + 465520);
  conv2d_50_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 465520);
  eltwise_51_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_51_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(51, 2, { eltwise_47_output.data->data,conv2d_50_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_51_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(51, 1, { eltwise_51_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_55(_stai_network_context* net_ctx)
{
  eltwise_51_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_51_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  conv2d_54_output_array.data = AI_PTR(net_ctx->_activations[0] + 235120);
  conv2d_54_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 235120);
  eltwise_55_output_array.data = AI_PTR(net_ctx->_activations[0] + 115200);
  eltwise_55_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 115200);
  _STAI_NETWORK_EVENT_NODE_START_CB(55, 2, { eltwise_51_output.data->data,conv2d_54_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_55_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(55, 1, { eltwise_55_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_59(_stai_network_context* net_ctx)
{
  eltwise_55_output_array.data = AI_PTR(net_ctx->_activations[0] + 115200);
  eltwise_55_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 115200);
  conv2d_58_output_array.data = AI_PTR(net_ctx->_activations[0] + 465520);
  conv2d_58_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 465520);
  eltwise_59_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_59_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(59, 2, { eltwise_55_output.data->data,conv2d_58_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_59_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(59, 1, { eltwise_59_output.data->data});
}
void forward_lite_concat_concat_61(_stai_network_context* net_ctx)
{
  eltwise_59_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_59_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  nl_60_nl_output_array.data = AI_PTR(net_ctx->_activations[0] + 350320);
  nl_60_nl_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 350320);
  concat_61_output_array.data = AI_PTR(net_ctx->_activations[0] + 115200);
  concat_61_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 115200);
  _STAI_NETWORK_EVENT_NODE_START_CB(61, 2, { eltwise_59_output.data->data,nl_60_nl_output.data->data});
  forward_concat(&concat_61_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(61, 1, { concat_61_output.data->data});
}
void forward_lite_clip_integer_nl_102_nl(_stai_network_context* net_ctx)
{
  conv2d_102_output_array.data = AI_PTR(net_ctx->_activations[0] + 116224);
  conv2d_102_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 116224);
  nl_102_nl_output_array.data = AI_PTR(net_ctx->_activations[0] + 173824);
  nl_102_nl_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 173824);
  _STAI_NETWORK_EVENT_NODE_START_CB(102, 1, { conv2d_102_output.data->data});
  forward_clip_integer(&nl_102_nl_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(102, 1, { nl_102_nl_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_69(_stai_network_context* net_ctx)
{
  conv2d_65_output_array.data = AI_PTR(net_ctx->_activations[0] + 116224);
  conv2d_65_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 116224);
  conv2d_68_output_array.data = AI_PTR(net_ctx->_activations[0] + 231424);
  conv2d_68_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 231424);
  eltwise_69_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_69_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(69, 2, { conv2d_65_output.data->data,conv2d_68_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_69_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(69, 1, { eltwise_69_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_73(_stai_network_context* net_ctx)
{
  eltwise_69_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_69_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  conv2d_72_output_array.data = AI_PTR(net_ctx->_activations[0] + 231424);
  conv2d_72_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 231424);
  eltwise_73_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  eltwise_73_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  _STAI_NETWORK_EVENT_NODE_START_CB(73, 2, { eltwise_69_output.data->data,conv2d_72_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_73_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(73, 1, { eltwise_73_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_77(_stai_network_context* net_ctx)
{
  eltwise_73_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  eltwise_73_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  conv2d_76_output_array.data = AI_PTR(net_ctx->_activations[0] + 231424);
  conv2d_76_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 231424);
  eltwise_77_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_77_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(77, 2, { eltwise_73_output.data->data,conv2d_76_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_77_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(77, 1, { eltwise_77_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_81(_stai_network_context* net_ctx)
{
  eltwise_77_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_77_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  conv2d_80_output_array.data = AI_PTR(net_ctx->_activations[0] + 231424);
  conv2d_80_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 231424);
  eltwise_81_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  eltwise_81_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  _STAI_NETWORK_EVENT_NODE_START_CB(81, 2, { eltwise_77_output.data->data,conv2d_80_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_81_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(81, 1, { eltwise_81_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_85(_stai_network_context* net_ctx)
{
  eltwise_81_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  eltwise_81_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  conv2d_84_output_array.data = AI_PTR(net_ctx->_activations[0] + 231424);
  conv2d_84_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 231424);
  eltwise_85_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_85_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(85, 2, { eltwise_81_output.data->data,conv2d_84_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_85_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(85, 1, { eltwise_85_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_89(_stai_network_context* net_ctx)
{
  eltwise_85_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_85_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  conv2d_88_output_array.data = AI_PTR(net_ctx->_activations[0] + 231424);
  conv2d_88_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 231424);
  eltwise_89_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  eltwise_89_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  _STAI_NETWORK_EVENT_NODE_START_CB(89, 2, { eltwise_85_output.data->data,conv2d_88_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_89_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(89, 1, { eltwise_89_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_93(_stai_network_context* net_ctx)
{
  eltwise_89_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  eltwise_89_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  conv2d_92_output_array.data = AI_PTR(net_ctx->_activations[0] + 231424);
  conv2d_92_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 231424);
  eltwise_93_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_93_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(93, 2, { eltwise_89_output.data->data,conv2d_92_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_93_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(93, 1, { eltwise_93_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_97(_stai_network_context* net_ctx)
{
  eltwise_93_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_93_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  conv2d_96_output_array.data = AI_PTR(net_ctx->_activations[0] + 231424);
  conv2d_96_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 231424);
  eltwise_97_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  eltwise_97_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  _STAI_NETWORK_EVENT_NODE_START_CB(97, 2, { eltwise_93_output.data->data,conv2d_96_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_97_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(97, 1, { eltwise_97_output.data->data});
}
void forward_lite_eltwise_integer_INT8_eltwise_101(_stai_network_context* net_ctx)
{
  eltwise_97_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  eltwise_97_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  conv2d_100_output_array.data = AI_PTR(net_ctx->_activations[0] + 231424);
  conv2d_100_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 231424);
  eltwise_101_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_101_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(101, 2, { eltwise_97_output.data->data,conv2d_100_output.data->data});
  forward_eltwise_integer_INT8(&eltwise_101_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(101, 1, { eltwise_101_output.data->data});
}
void forward_lite_concat_concat_103(_stai_network_context* net_ctx)
{
  eltwise_101_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  eltwise_101_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  nl_102_nl_output_array.data = AI_PTR(net_ctx->_activations[0] + 173824);
  nl_102_nl_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 173824);
  concat_103_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  concat_103_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  _STAI_NETWORK_EVENT_NODE_START_CB(103, 2, { eltwise_101_output.data->data,nl_102_nl_output.data->data});
  forward_concat(&concat_103_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(103, 1, { concat_103_output.data->data});
}
void forward_lite_concat_concat_111(_stai_network_context* net_ctx)
{
  conv2d_107_output_array.data = AI_PTR(net_ctx->_activations[0] + 59648);
  conv2d_107_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 59648);
  pool_108_output_array.data = AI_PTR(net_ctx->_activations[0] + 88448);
  pool_108_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 88448);
  pool_109_output_array.data = AI_PTR(net_ctx->_activations[0] + 28800);
  pool_109_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 28800);
  pool_110_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  pool_110_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  concat_111_output_array.data = AI_PTR(net_ctx->_activations[0] + 576000);
  concat_111_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 576000);
  _STAI_NETWORK_EVENT_NODE_START_CB(111, 4, { conv2d_107_output.data->data,pool_108_output.data->data,pool_109_output.data->data,pool_110_output.data->data});
  forward_concat(&concat_111_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(111, 1, { concat_111_output.data->data});
}
void forward_lite_concat_concat_124(_stai_network_context* net_ctx)
{
  conv2d_122_output_array.data = AI_PTR(net_ctx->_activations[0] + 88448);
  conv2d_122_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 88448);
  conv2d_123_output_array.data = AI_PTR(net_ctx->_activations[0] + 59648);
  conv2d_123_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 59648);
  concat_124_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  concat_124_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(124, 2, { conv2d_122_output.data->data,conv2d_123_output.data->data});
  forward_concat(&concat_124_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(124, 1, { concat_124_output.data->data});
}
void forward_lite_upsample_nearest_resize_127(_stai_network_context* net_ctx)
{
  conv2d_126_output_array.data = AI_PTR(net_ctx->_activations[0] + 1024);
  conv2d_126_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 1024);
  resize_127_output_array.data = AI_PTR(net_ctx->_activations[0] + 29824);
  resize_127_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 29824);
  _STAI_NETWORK_EVENT_NODE_START_CB(127, 1, { conv2d_126_output.data->data});
  forward_upsample_nearest(&resize_127_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(127, 1, { resize_127_output.data->data});
}
void forward_lite_concat_concat_128(_stai_network_context* net_ctx)
{
  resize_127_output_array.data = AI_PTR(net_ctx->_activations[0] + 29824);
  resize_127_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 29824);
  conv2d_104_output_array.data = AI_PTR(net_ctx->_activations[0] + 172800);
  conv2d_104_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 172800);
  concat_128_output_array.data = AI_PTR(net_ctx->_activations[0] + 576000);
  concat_128_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 576000);
  _STAI_NETWORK_EVENT_NODE_START_CB(128, 2, { resize_127_output.data->data,conv2d_104_output.data->data});
  forward_concat(&concat_128_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(128, 1, { concat_128_output.data->data});
}
void forward_lite_concat_concat_140(_stai_network_context* net_ctx)
{
  conv2d_138_output_array.data = AI_PTR(net_ctx->_activations[0] + 150000);
  conv2d_138_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 150000);
  conv2d_139_output_array.data = AI_PTR(net_ctx->_activations[0] + 29824);
  conv2d_139_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 29824);
  concat_140_output_array.data = AI_PTR(net_ctx->_activations[0] + 207600);
  concat_140_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 207600);
  _STAI_NETWORK_EVENT_NODE_START_CB(140, 2, { conv2d_138_output.data->data,conv2d_139_output.data->data});
  forward_concat(&concat_140_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(140, 1, { concat_140_output.data->data});
}
void forward_lite_upsample_nearest_resize_143(_stai_network_context* net_ctx)
{
  conv2d_142_output_array.data = AI_PTR(net_ctx->_activations[0] + 288000);
  conv2d_142_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 288000);
  resize_143_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  resize_143_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  _STAI_NETWORK_EVENT_NODE_START_CB(143, 1, { conv2d_142_output.data->data});
  forward_upsample_nearest(&resize_143_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(143, 1, { resize_143_output.data->data});
}
void forward_lite_concat_concat_144(_stai_network_context* net_ctx)
{
  resize_143_output_array.data = AI_PTR(net_ctx->_activations[0] + 57600);
  resize_143_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 57600);
  conv2d_62_output_array.data = AI_PTR(net_ctx->_activations[0] + 345600);
  conv2d_62_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 345600);
  concat_144_output_array.data = AI_PTR(net_ctx->_activations[0] + 576000);
  concat_144_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 576000);
  _STAI_NETWORK_EVENT_NODE_START_CB(144, 2, { resize_143_output.data->data,conv2d_62_output.data->data});
  forward_concat(&concat_144_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(144, 1, { concat_144_output.data->data});
}
void forward_lite_concat_concat_156(_stai_network_context* net_ctx)
{
  conv2d_154_output_array.data = AI_PTR(net_ctx->_activations[0] + 145024);
  conv2d_154_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 145024);
  conv2d_155_output_array.data = AI_PTR(net_ctx->_activations[0] + 29824);
  conv2d_155_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 29824);
  concat_156_output_array.data = AI_PTR(net_ctx->_activations[0] + 345600);
  concat_156_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 345600);
  _STAI_NETWORK_EVENT_NODE_START_CB(156, 2, { conv2d_154_output.data->data,conv2d_155_output.data->data});
  forward_concat(&concat_156_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(156, 1, { concat_156_output.data->data});
}
void forward_lite_concat_concat_174(_stai_network_context* net_ctx)
{
  conv2d_173_output_array.data = AI_PTR(net_ctx->_activations[0] + 345600);
  conv2d_173_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 345600);
  conv2d_142_output_array.data = AI_PTR(net_ctx->_activations[0] + 288000);
  conv2d_142_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 288000);
  concat_174_output_array.data = AI_PTR(net_ctx->_activations[0] + 403200);
  concat_174_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 403200);
  _STAI_NETWORK_EVENT_NODE_START_CB(174, 2, { conv2d_173_output.data->data,conv2d_142_output.data->data});
  forward_concat(&concat_174_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(174, 1, { concat_174_output.data->data});
}
void forward_lite_concat_concat_186(_stai_network_context* net_ctx)
{
  conv2d_184_output_array.data = AI_PTR(net_ctx->_activations[0] + 380400);
  conv2d_184_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 380400);
  conv2d_185_output_array.data = AI_PTR(net_ctx->_activations[0] + 260224);
  conv2d_185_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 260224);
  concat_186_output_array.data = AI_PTR(net_ctx->_activations[0] + 438000);
  concat_186_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 438000);
  _STAI_NETWORK_EVENT_NODE_START_CB(186, 2, { conv2d_184_output.data->data,conv2d_185_output.data->data});
  forward_concat(&concat_186_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(186, 1, { concat_186_output.data->data});
}
void forward_lite_concat_concat_204(_stai_network_context* net_ctx)
{
  conv2d_203_output_array.data = AI_PTR(net_ctx->_activations[0] + 375424);
  conv2d_203_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 375424);
  conv2d_126_output_array.data = AI_PTR(net_ctx->_activations[0] + 1024);
  conv2d_126_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 1024);
  concat_204_output_array.data = AI_PTR(net_ctx->_activations[0] + 404224);
  concat_204_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 404224);
  _STAI_NETWORK_EVENT_NODE_START_CB(204, 2, { conv2d_203_output.data->data,conv2d_126_output.data->data});
  forward_concat(&concat_204_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(204, 1, { concat_204_output.data->data});
}
void forward_lite_concat_concat_216(_stai_network_context* net_ctx)
{
  conv2d_214_output_array.data = AI_PTR(net_ctx->_activations[0] + 409712);
  conv2d_214_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 409712);
  conv2d_215_output_array.data = AI_PTR(net_ctx->_activations[0] + 1024);
  conv2d_215_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 1024);
  concat_216_output_array.data = AI_PTR(net_ctx->_activations[0] + 438512);
  concat_216_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 438512);
  _STAI_NETWORK_EVENT_NODE_START_CB(216, 2, { conv2d_214_output.data->data,conv2d_215_output.data->data});
  forward_concat(&concat_216_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(216, 1, { concat_216_output.data->data});
}
void forward_lite_concat_concat_230(_stai_network_context* net_ctx)
{
  conv2d_229_output_array.data = AI_PTR(net_ctx->_activations[0] + 14912);
  conv2d_229_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 14912);
  conv2d_228_output_array.data = AI_PTR(net_ctx->_activations[0] + 17612);
  conv2d_228_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 17612);
  conv2d_223_output_array.data = AI_PTR(net_ctx->_activations[0] + 375424);
  conv2d_223_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 375424);
  concat_230_output_array.data = AI_PTR(net_ctx->_activations[0] + 0);
  concat_230_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 0);
  _STAI_NETWORK_EVENT_NODE_START_CB(230, 3, { conv2d_229_output.data->data,conv2d_228_output.data->data,conv2d_223_output.data->data});
  forward_concat(&concat_230_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(230, 1, { concat_230_output.data->data});
}
void forward_lite_concat_concat_200(_stai_network_context* net_ctx)
{
  conv2d_199_output_array.data = AI_PTR(net_ctx->_activations[0] + 260224);
  conv2d_199_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 260224);
  conv2d_198_output_array.data = AI_PTR(net_ctx->_activations[0] + 20252);
  conv2d_198_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 20252);
  conv2d_193_output_array.data = AI_PTR(net_ctx->_activations[0] + 24);
  conv2d_193_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 24);
  concat_200_output_array.data = AI_PTR(net_ctx->_activations[0] + 271024);
  concat_200_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 271024);
  _STAI_NETWORK_EVENT_NODE_START_CB(200, 3, { conv2d_199_output.data->data,conv2d_198_output.data->data,conv2d_193_output.data->data});
  forward_concat(&concat_200_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(200, 1, { concat_200_output.data->data});
}
void forward_lite_concat_concat_170(_stai_network_context* net_ctx)
{
  conv2d_169_output_array.data = AI_PTR(net_ctx->_activations[0] + 31052);
  conv2d_169_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 31052);
  conv2d_168_output_array.data = AI_PTR(net_ctx->_activations[0] + 74252);
  conv2d_168_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 74252);
  conv2d_163_output_array.data = AI_PTR(net_ctx->_activations[0] + 20252);
  conv2d_163_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 20252);
  concat_170_output_array.data = AI_PTR(net_ctx->_activations[0] + 85052);
  concat_170_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 85052);
  _STAI_NETWORK_EVENT_NODE_START_CB(170, 3, { conv2d_169_output.data->data,conv2d_168_output.data->data,conv2d_163_output.data->data});
  forward_concat(&concat_170_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(170, 1, { concat_170_output.data->data});
}

/*****************************************************************************/


static const ai_u32 conversion_0_t_in_0_shape_h_w_ch_d_prod_const_u32 = 691200;
static const ai_u8 conversion_0_t_in_0_fmt_zero_const_u8 = 0;
static const ai_i8 conversion_0_t_out_0_fmt_zero_const_s8 = -128;

static const ai_u16 conv2d_1_t_in_0_shape_w_const_u16 = 480;
static const ai_u16 conv2d_1_t_out_0_shape_ch_const_u16 = 12;
static const ai_u16 conv2d_1_t_weight_0_shape_w_const_u16 = 3;
static const ai_i32 conv2d_1_l_pad_W_0_const_s32 = 0;
static const ai_u16 conv2d_1_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_1_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_1_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_1_t_in_0_fmt_scale_const_f32 = 0.003921568859368563f;
static const ai_float conv2d_1_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_1_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.009051600471138954f, 0.023073982447385788f, 0.009102975018322468f, 0.016915494576096535f, 0.011019204743206501f, 0.015848135575652122f, 0.00375432544387877f, 0.012638665735721588f, 0.010477466508746147f, 0.004430728033185005f, 0.010059414431452751f, 0.0069599635899066925f);
static const ai_layer_format_type conv2d_1_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_1_t_out_0_shape_w_const_u16 = 240;

static const ai_i8 conv2d_2_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_2_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_2_pad_before_t_in_0_shape_h_const_u32 = 240;

static const ai_u16 conv2d_2_t_in_0_shape_w_const_u16 = 242;
static const ai_u16 conv2d_2_t_in_0_shape_h_const_u16 = 242;
static const ai_u16 conv2d_2_t_in_0_shape_ch_const_u16 = 12;
static const ai_u16 conv2d_2_t_out_0_shape_ch_const_u16 = 16;
static const ai_i8 conv2d_2_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_2_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_2_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_2_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_2_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0013350624358281493f, 0.0020581805147230625f, 0.0013124205870553851f, 0.003101866692304611f, 0.0016438751481473446f, 0.0014459614176303148f, 0.001234065624885261f, 0.0011877532815560699f, 0.0034069414250552654f, 0.002246481366455555f, 0.0007759822183288634f, 0.0012205749517306685f, 0.00066309270914644f, 0.0008667028741911054f, 0.0013949538115411997f, 0.000679207150824368f);
static const ai_layer_format_type conv2d_2_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_2_t_out_0_shape_w_const_u16 = 240;
static const ai_u16 conv2d_2_t_out_0_shape_h_const_u16 = 240;

static const ai_i8 conv2d_3_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_3_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_3_pad_before_t_in_0_shape_h_const_u32 = 240;

static const ai_u16 conv2d_3_t_in_0_shape_w_const_u16 = 242;
static const ai_u16 conv2d_3_t_in_0_shape_h_const_u16 = 242;
static const ai_u16 conv2d_3_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_3_l_stride_1_const_u16 = 2;
static const ai_u16 conv2d_3_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_3_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_3_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_3_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_3_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_3_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.015499096363782883f, 0.005107687320560217f, 0.009858940728008747f, 0.01163395680487156f, 0.012885139323771f, 0.010491374880075455f, 0.009606272913515568f, 0.011808397248387337f, 0.012981901876628399f, 0.010528044775128365f, 0.027412261813879013f, 0.013708310201764107f, 0.021060798317193985f, 0.004426857922226191f, 0.008542447350919247f, 0.02118363045156002f);
static const ai_u16 conv2d_3_t_out_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_3_t_out_0_shape_h_const_u16 = 120;

static const ai_u16 conv2d_4_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_4_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_4_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_4_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_4_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_4_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_4_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_4_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_4_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_4_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_4_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.012765633873641491f, 0.006501840893179178f, 0.005950802005827427f, 0.005696170963346958f, 0.009852386079728603f, 0.005292026791721582f, 0.007760169450193644f, 0.006524891592562199f, 0.008023004047572613f, 0.007949880324304104f, 0.007469512522220612f, 0.007335164584219456f, 0.01204663049429655f, 0.01533410046249628f, 0.008323192596435547f, 0.009261801838874817f, 0.005759604275226593f, 0.004323070403188467f, 0.007607345934957266f, 0.010311661288142204f, 0.00789258349686861f, 0.007563149556517601f, 0.00894690491259098f, 0.008239641785621643f, 0.0067688217386603355f, 0.009259823709726334f, 0.00996317993849516f, 0.011265008710324764f, 0.016334492713212967f, 0.009146345779299736f, 0.007887890562415123f, 0.010056102648377419f);
static const ai_layer_format_type conv2d_4_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_18_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_18_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_18_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_18_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_18_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_18_t_out_0_shape_ch_const_u16 = 16;
static const ai_i8 conv2d_18_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_18_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_18_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_18_t_out_0_fmt_scale_const_f32 = 0.07342687994241714f;
static const ai_float conv2d_18_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004878824111074209f, 0.005916967988014221f, 0.004912885371595621f, 0.007453605066984892f, 0.005214632023125887f, 0.005129396449774504f, 0.006081981584429741f, 0.005333442706614733f, 0.006843999028205872f, 0.008860393427312374f, 0.006644594483077526f, 0.004131062421947718f, 0.00621121795848012f, 0.00516447052359581f, 0.005498080980032682f, 0.0036718910560011864f);
static const ai_layer_format_type conv2d_18_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_5_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_5_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_5_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_5_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_5_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_5_t_out_0_shape_ch_const_u16 = 16;
static const ai_i8 conv2d_5_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_5_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_5_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_5_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_5_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0028771567158401012f, 0.002971206558868289f, 0.0029479661025106907f, 0.002941066399216652f, 0.006246954668313265f, 0.002711474196985364f, 0.002886801026761532f, 0.001109068631194532f, 0.007442271336913109f, 0.0029119683895260096f, 0.0026409628335386515f, 0.004524447023868561f, 0.0036873978096991777f, 0.003138757310807705f, 0.0027316268533468246f, 0.004670268855988979f);
static const ai_layer_format_type conv2d_5_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_6_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_6_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_6_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_6_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_6_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_6_t_out_0_shape_ch_const_u16 = 16;
static const ai_i8 conv2d_6_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_6_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_6_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_6_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_6_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005530482158064842f, 0.003246879670768976f, 0.005801995750516653f, 0.0006925588822923601f, 0.010119553655385971f, 0.002637022640556097f, 0.005010108929127455f, 0.0022279792465269566f, 0.006180706433951855f, 0.0043721585534513f, 0.005818614270538092f, 0.004855418112128973f, 0.005383321084082127f, 0.0008854682091623545f, 0.004855476785451174f, 0.005841509904712439f);
static const ai_layer_format_type conv2d_6_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_7_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_7_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_7_pad_before_t_in_0_shape_h_const_u32 = 120;

static const ai_u16 conv2d_7_t_in_0_shape_w_const_u16 = 122;
static const ai_u16 conv2d_7_t_in_0_shape_h_const_u16 = 122;
static const ai_u16 conv2d_7_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_7_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_7_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_7_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_7_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_7_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_7_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_7_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.007717083673924208f, 0.005354620050638914f, 0.003963332157582045f, 0.01577882096171379f, 0.004103833809494972f, 0.021821610629558563f, 0.005308533553034067f, 0.014214735478162766f, 0.005468466319143772f, 0.02712159976363182f, 0.010690744034945965f, 0.011521879583597183f, 0.0032996851950883865f, 0.010502382181584835f, 0.007527869660407305f, 0.0024922797456383705f);
static const ai_u16 conv2d_7_t_out_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_7_t_out_0_shape_h_const_u16 = 120;

static const ai_u16 conv2d_8_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_8_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_8_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_8_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_8_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_8_t_out_0_shape_ch_const_u16 = 16;
static const ai_i8 conv2d_8_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_8_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_8_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_8_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_8_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0064894878305494785f, 0.0021603135392069817f, 0.002640829887241125f, 0.003903627162799239f, 0.0034540132619440556f, 0.0073530711233615875f, 0.0025536278262734413f, 0.0033683429937809706f, 0.0025397902354598045f, 0.0031567239202558994f, 0.0027784286066889763f, 0.0020190784707665443f, 0.003869004314765334f, 0.0017249276861548424f, 0.006443334743380547f, 0.0045461650006473064f);
static const ai_layer_format_type conv2d_8_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_10_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_10_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_10_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_10_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_10_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_10_t_out_0_shape_ch_const_u16 = 16;
static const ai_i8 conv2d_10_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_10_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_10_t_in_0_fmt_scale_const_f32 = 0.04025563970208168f;
static const ai_float conv2d_10_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_10_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0015364261344075203f, 0.0035276080016046762f, 0.00224679964594543f, 0.005758832208812237f, 0.0018870494095608592f, 0.002913143951445818f, 0.007032019551843405f, 0.0016868666280061007f, 0.0007856243755668402f, 0.0022620465606451035f, 0.0007669439655728638f, 0.0036236587911844254f, 0.004667302127927542f, 0.0011846852721646428f, 0.0032787728123366833f, 0.0018257609335705638f);
static const ai_layer_format_type conv2d_10_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_11_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_11_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_11_pad_before_t_in_0_shape_h_const_u32 = 120;

static const ai_u16 conv2d_11_t_in_0_shape_w_const_u16 = 122;
static const ai_u16 conv2d_11_t_in_0_shape_h_const_u16 = 122;
static const ai_u16 conv2d_11_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_11_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_11_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_11_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_11_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_11_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_11_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_11_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.007488768082112074f, 0.01145116426050663f, 0.011452521197497845f, 0.018932107836008072f, 0.009546585381031036f, 0.013219633139669895f, 0.00219642068259418f, 0.02844504825770855f, 0.03170512616634369f, 0.009450821205973625f, 0.06716831028461456f, 0.005284794606268406f, 0.004289583303034306f, 0.02311939001083374f, 0.005952714942395687f, 0.021847814321517944f);
static const ai_u16 conv2d_11_t_out_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_11_t_out_0_shape_h_const_u16 = 120;

static const ai_u16 conv2d_12_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_12_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_12_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_12_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_12_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_12_t_out_0_shape_ch_const_u16 = 16;
static const ai_i8 conv2d_12_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_12_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_12_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_12_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_12_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0034571599680930376f, 0.004953574389219284f, 0.0037064100615680218f, 0.001920538954436779f, 0.002458315109834075f, 0.0049470216035842896f, 0.004479669500142336f, 0.004917004145681858f, 0.002417991403490305f, 0.00529299583286047f, 0.00793064758181572f, 0.004094764124602079f, 0.0051102414727211f, 0.004383689258247614f, 0.0042091431096196175f, 0.005708296783268452f);
static const ai_layer_format_type conv2d_12_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_14_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_14_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_14_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_14_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_14_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_14_t_out_0_shape_ch_const_u16 = 16;
static const ai_i8 conv2d_14_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_14_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_14_t_in_0_fmt_scale_const_f32 = 0.05151485279202461f;
static const ai_float conv2d_14_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_14_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0016744228778406978f, 0.004523036535829306f, 0.0008070781477726996f, 0.0015147090889513493f, 0.0019157400820404291f, 0.00297007174231112f, 0.0019677479285746813f, 0.002086223568767309f, 0.0008929754258133471f, 0.0011658273870125413f, 0.0023975239600986242f, 0.0033203542698174715f, 0.005833934526890516f, 0.00220865523442626f, 0.001062940456904471f, 0.00308794598095119f);
static const ai_layer_format_type conv2d_14_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_15_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_15_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_15_pad_before_t_in_0_shape_h_const_u32 = 120;

static const ai_u16 conv2d_15_t_in_0_shape_w_const_u16 = 122;
static const ai_u16 conv2d_15_t_in_0_shape_h_const_u16 = 122;
static const ai_u16 conv2d_15_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_15_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_15_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_15_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_15_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_15_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_15_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_15_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.016139943152666092f, 0.008273540064692497f, 0.020594986155629158f, 0.007771236822009087f, 0.013119110837578773f, 0.008264358155429363f, 0.01820993423461914f, 0.012905003502964973f, 0.03397471830248833f, 0.025732556357979774f, 0.006935088895261288f, 0.015600134618580341f, 0.006772286724299192f, 0.0075708432123064995f, 0.016230465844273567f, 0.01643625646829605f);
static const ai_u16 conv2d_15_t_out_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_15_t_out_0_shape_h_const_u16 = 120;

static const ai_u16 conv2d_16_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_16_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_16_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_16_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_16_t_in_0_shape_ch_const_u16 = 16;
static const ai_u16 conv2d_16_t_out_0_shape_ch_const_u16 = 16;
static const ai_i8 conv2d_16_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_16_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_16_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_16_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_16_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004345639143139124f, 0.005257141310721636f, 0.004806721583008766f, 0.009192573837935925f, 0.004313800483942032f, 0.005758299957960844f, 0.004872310906648636f, 0.006624022964388132f, 0.0038439338095486164f, 0.007934754714369774f, 0.005210747942328453f, 0.005739888176321983f, 0.0039551896043121815f, 0.0123387910425663f, 0.007193719036877155f, 0.0034121754579246044f);
static const ai_layer_format_type conv2d_16_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;



static const ai_u16 conv2d_20_t_in_0_shape_w_const_u16 = 120;
static const ai_u16 conv2d_20_t_in_0_shape_h_const_u16 = 120;
static const ai_u16 conv2d_20_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_20_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_20_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_20_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_20_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_20_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_20_t_in_0_fmt_scale_const_f32 = 0.07342687994241714f;
static const ai_float conv2d_20_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_20_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0015756121138110757f, 0.0004286938637960702f, 0.002138708019629121f, 0.001119945547543466f, 0.0024181227199733257f, 0.001392854261212051f, 0.0011350269196555018f, 0.0010263060685247183f, 0.002284874441102147f, 0.002652003662660718f, 0.000750857696402818f, 0.002770783146843314f, 0.0007018655305728316f, 0.0020729319658130407f, 0.0016683479771018028f, 0.0022561780642718077f, 0.0015974321868270636f, 0.0013680816628038883f, 0.0011787452967837453f, 0.0013773677637800574f, 0.0015358092496171594f, 0.0027512190863490105f, 0.0008803062373772264f, 0.0011015570489689708f, 0.0014294475549831986f, 0.0012553709093481302f, 0.0007989020668901503f, 0.005526220425963402f, 0.0011238029692322016f, 0.002506936900317669f, 0.0016639040550217032f, 0.0017850506119430065f);
static const ai_layer_format_type conv2d_20_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_21_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_21_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_21_pad_before_t_in_0_shape_h_const_u32 = 120;

static const ai_u16 conv2d_21_t_in_0_shape_w_const_u16 = 122;
static const ai_u16 conv2d_21_t_in_0_shape_h_const_u16 = 122;
static const ai_u16 conv2d_21_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_21_l_stride_1_const_u16 = 2;
static const ai_u16 conv2d_21_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_21_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_21_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_21_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_21_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_21_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0031930988188833f, 0.013630405999720097f, 0.003452484030276537f, 0.007453580386936665f, 0.002415337832644582f, 0.00461928965523839f, 0.004617640748620033f, 0.004904384724795818f, 0.002581486012786627f, 0.005310429260134697f, 0.005941348150372505f, 0.0024989768862724304f, 0.007608453743159771f, 0.003023296594619751f, 0.006884465925395489f, 0.002223379909992218f, 0.0036632362753152847f, 0.00328644085675478f, 0.004304730799049139f, 0.003928772639483213f, 0.0034067535307258368f, 0.0027593851555138826f, 0.0033387430012226105f, 0.007497424725443125f, 0.004671938251703978f, 0.004981200210750103f, 0.011682760901749134f, 0.0024800715036690235f, 0.008220558986067772f, 0.006875843740999699f, 0.007741618901491165f, 0.0024045829195529222f);
static const ai_u16 conv2d_21_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_21_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_22_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_22_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_22_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_22_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_22_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_22_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_22_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_22_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_22_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_22_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_22_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0037227526772767305f, 0.0038804817013442516f, 0.0034694422502070665f, 0.004752522800117731f, 0.007284839171916246f, 0.005371406674385071f, 0.0046579972840845585f, 0.0048223817721009254f, 0.0062270634807646275f, 0.004408399108797312f, 0.012755059637129307f, 0.003807562869042158f, 0.005732208956032991f, 0.004805315751582384f, 0.0056821065954864025f, 0.00496427807956934f, 0.004040996544063091f, 0.0027469813358038664f, 0.004762113559991121f, 0.006280886009335518f, 0.005320444703102112f, 0.0030261543579399586f, 0.0032238541170954704f, 0.003381936578080058f, 0.004241654649376869f, 0.005343352444469929f, 0.006451557856053114f, 0.008070386946201324f, 0.005057129077613354f, 0.0046051000244915485f, 0.003673407481983304f, 0.004870581440627575f, 0.003245480125769973f, 0.004204908851534128f, 0.003645577933639288f, 0.00685410900041461f, 0.004444900434464216f, 0.004690144211053848f, 0.007492792326956987f, 0.003984943963587284f, 0.003965596202760935f, 0.0046503194607794285f, 0.004676845856010914f, 0.0045172967948019505f, 0.004370718263089657f, 0.005089243408292532f, 0.006673191674053669f, 0.007249123882502317f, 0.007287655491381884f, 0.004416553769260645f, 0.005953837651759386f, 0.004775467794388533f, 0.010587260127067566f, 0.004073426593095064f, 0.005134057719260454f, 0.006876446306705475f, 0.005124446004629135f, 0.0026681169401854277f, 0.0047650448977947235f, 0.007104038260877132f, 0.006616492290049791f, 0.003130083903670311f, 0.003973263781517744f, 0.005511484108865261f);
static const ai_layer_format_type conv2d_22_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_60_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_60_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_60_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_60_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_60_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_60_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_60_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_60_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_60_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_60_t_out_0_fmt_scale_const_f32 = 0.12131952494382858f;
static const ai_float conv2d_60_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0027754108887165785f, 0.0065709506161510944f, 0.0029393667355179787f, 0.0049867513589560986f, 0.004867258481681347f, 0.00501546636223793f, 0.0037885019555687904f, 0.005108192563056946f, 0.0024032904766499996f, 0.0031508528627455235f, 0.0044529796577990055f, 0.003499374957755208f, 0.003041877644136548f, 0.0027775780763477087f, 0.002450366970151663f, 0.005202508065849543f, 0.004123298916965723f, 0.003638099180534482f, 0.006332096643745899f, 0.0038219718262553215f, 0.004833525512367487f, 0.003071028273552656f, 0.003152199788019061f, 0.003934843931347132f, 0.0025808257050812244f, 0.0028808286879211664f, 0.0038227220065891743f, 0.0027982830069959164f, 0.004684952553361654f, 0.0035911300219595432f, 0.005109915044158697f, 0.005504842381924391f);
static const ai_layer_format_type conv2d_60_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_23_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_23_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_23_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_23_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_23_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_23_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_23_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_23_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_23_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_23_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_23_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.00578721147030592f, 0.002226792508736253f, 0.0017881168751046062f, 0.0021891791839152575f, 0.002368202432990074f, 0.001969395438209176f, 0.0025266814045608044f, 0.00336254108697176f, 0.002640608698129654f, 0.002551976591348648f, 0.002714655827730894f, 0.0025444861967116594f, 0.0034879690501838923f, 0.0026481845416128635f, 0.0019962748046964407f, 0.002817608416080475f, 0.0022761677391827106f, 0.0025993569288402796f, 0.001538723474368453f, 0.0028286699671298265f, 0.0018838181858882308f, 0.0024886869359761477f, 0.003155921120196581f, 0.002781120827421546f, 0.0021861018612980843f, 0.0025371769443154335f, 0.0025593964383006096f, 0.002434301655739546f, 0.002442839788272977f, 0.004129431676119566f, 0.0015763442497700453f, 0.001829282846301794f);
static const ai_layer_format_type conv2d_23_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_24_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_24_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_24_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_24_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_24_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_24_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_24_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_24_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_24_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_24_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_24_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002077380195260048f, 0.0011171665973961353f, 0.0018321743700653315f, 0.0006147699896246195f, 0.001983726629987359f, 0.0015720488736405969f, 0.001655586645938456f, 0.002527948236092925f, 0.002539756940677762f, 0.001030491548590362f, 0.002056177007034421f, 0.0033840590622276068f, 0.0021251896396279335f, 0.0008139406563714147f, 0.002752890344709158f, 0.0029000230133533478f, 0.002303206827491522f, 0.0015388268511742353f, 0.0024394297506660223f, 0.0008087032474577427f, 0.0013269014889374375f, 0.002542094560340047f, 0.0018058919813483953f, 0.001967307645827532f, 0.00114156783092767f, 0.0016177119687199593f, 0.00042364836554042995f, 0.003042565193027258f, 0.0011034772032871842f, 0.0037878919392824173f, 0.0013344185426831245f, 0.0013461069902405143f);
static const ai_layer_format_type conv2d_24_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_25_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_25_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_25_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_25_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_25_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_25_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_25_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_25_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_25_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_25_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_25_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_25_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_25_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.019480248913168907f, 0.030287031084299088f, 0.00640630628913641f, 0.018967321142554283f, 0.02092781662940979f, 0.04008733108639717f, 0.017219984903931618f, 0.0052144513465464115f, 0.008336486294865608f, 0.025471176952123642f, 0.018340710550546646f, 0.004736968781799078f, 0.02024892158806324f, 0.01588870957493782f, 0.002061487641185522f, 0.014054440893232822f, 0.010457118973135948f, 0.0330737940967083f, 0.02440047264099121f, 0.04160911589860916f, 0.02662789635360241f, 0.012132042087614536f, 0.010269716382026672f, 0.0034174551256000996f, 0.013545538298785686f, 0.013949227519333363f, 0.024325795471668243f, 0.026167169213294983f, 0.025436611846089363f, 0.006797270383685827f, 0.01390608586370945f, 0.013326311483979225f);
static const ai_u16 conv2d_25_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_25_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_26_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_26_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_26_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_26_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_26_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_26_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_26_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_26_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_26_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_26_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_26_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005523588042706251f, 0.0026501882821321487f, 0.0034540891647338867f, 0.0015235657338052988f, 0.004329352173954248f, 0.0025659704115241766f, 0.0031564640812575817f, 0.002492021070793271f, 0.00260382192209363f, 0.002565237460657954f, 0.001760769635438919f, 0.0010145343840122223f, 0.001885923556983471f, 0.0026132804341614246f, 0.002137440722435713f, 0.002901304978877306f, 0.0026160001289099455f, 0.0022818183060735464f, 0.0026620610151439905f, 0.002486628945916891f, 0.003211542498320341f, 0.0021509320940822363f, 0.0017171914223581553f, 0.0018274516332894564f, 0.0020946827717125416f, 0.0023391181603074074f, 0.002808080054819584f, 0.0028751969803124666f, 0.0031692124903202057f, 0.0011653081746771932f, 0.0011875872733071446f, 0.0018636505119502544f);
static const ai_layer_format_type conv2d_26_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_28_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_28_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_28_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_28_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_28_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_28_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_28_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_28_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_28_t_in_0_fmt_scale_const_f32 = 0.043797705322504044f;
static const ai_float conv2d_28_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_28_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0009678223286755383f, 0.0058950395323336124f, 0.0008117155521176755f, 0.002336695324629545f, 0.001086553791537881f, 0.0035568135790526867f, 0.004087553359568119f, 0.0007152752950787544f, 0.0008803110104054213f, 0.0009297486976720393f, 0.0009001411963254213f, 0.0018317948561161757f, 0.001103157177567482f, 0.0016227323794737458f, 0.0007814074051566422f, 0.0030790495220571756f, 0.0028377578128129244f, 0.001676754909567535f, 0.0026387975085526705f, 0.0015390090411528945f, 0.002804192015901208f, 0.0012463972670957446f, 0.000704084406606853f, 0.00562998978421092f, 0.001124173286370933f, 0.0013247651513665915f, 0.002421444281935692f, 0.001821196754463017f, 0.0025294795632362366f, 0.0020100236870348454f, 0.0033370773307979107f, 0.0007918635383248329f);
static const ai_layer_format_type conv2d_28_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_29_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_29_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_29_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_29_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_29_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_29_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_29_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_29_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_29_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_29_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_29_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_29_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_29_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.019926806911826134f, 0.003038161899894476f, 0.01656251586973667f, 0.008135611191391945f, 0.10096164792776108f, 0.007541071157902479f, 0.004034413490444422f, 0.02000170759856701f, 0.020564980804920197f, 0.024127710610628128f, 0.014890389516949654f, 0.0054166922345757484f, 0.010385273024439812f, 0.010980376042425632f, 0.0260399729013443f, 0.004513525404036045f, 0.0026865291874855757f, 0.01082189567387104f, 0.027084095403552055f, 0.015269792638719082f, 0.009818097576498985f, 0.015587136149406433f, 0.025344325229525566f, 0.009042887948453426f, 0.012162729166448116f, 0.006721130106598139f, 0.011224607937037945f, 0.008023744449019432f, 0.016483157873153687f, 0.012105202302336693f, 0.008449207991361618f, 0.01926346868276596f);
static const ai_u16 conv2d_29_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_29_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_30_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_30_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_30_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_30_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_30_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_30_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_30_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_30_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_30_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_30_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_30_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003329650266095996f, 0.0016375565901398659f, 0.0033507731277495623f, 0.0026562262792140245f, 0.002344282576814294f, 0.0031835075933486223f, 0.0015783536946401f, 0.0018446478061378002f, 0.003150966949760914f, 0.002756056608632207f, 0.0020840882789343596f, 0.0016383694019168615f, 0.0018145570065826178f, 0.001976982457563281f, 0.002536878688260913f, 0.002643174957484007f, 0.0022753847297281027f, 0.002872358774766326f, 0.0035411776043474674f, 0.0036251286510378122f, 0.003498742124065757f, 0.0019159469520673156f, 0.001187897869385779f, 0.0021206217352300882f, 0.0018809203756973147f, 0.002586406422778964f, 0.0027473210357129574f, 0.004042727407068014f, 0.002693196991458535f, 0.002792186103761196f, 0.002232231432572007f, 0.005089753773063421f);
static const ai_layer_format_type conv2d_30_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_32_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_32_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_32_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_32_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_32_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_32_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_32_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_32_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_32_t_in_0_fmt_scale_const_f32 = 0.05240605026483536f;
static const ai_float conv2d_32_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_32_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004230180289596319f, 0.0019527488620951772f, 0.001050175167620182f, 0.001866923295892775f, 0.002113993978127837f, 0.0012730809394270182f, 0.0010506587568670511f, 0.001570437802001834f, 0.0014399746432900429f, 0.000985431019216776f, 0.0018938133725896478f, 0.0013958230847492814f, 0.0025657275691628456f, 0.00201275828294456f, 0.002945991000160575f, 0.0014007409336045384f, 0.0017622056184336543f, 0.001899586757645011f, 0.0015250177821144462f, 0.0024761506356298923f, 0.001185699482448399f, 0.0009042457677423954f, 0.0006962562329135835f, 0.0025964800734072924f, 0.0025023033376783133f, 0.003947727847844362f, 0.0013994047185406089f, 0.0007595738279633224f, 0.0012868143385276198f, 0.0007424738723784685f, 0.0012758002849295735f, 0.0021372607443481684f);
static const ai_layer_format_type conv2d_32_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_33_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_33_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_33_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_33_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_33_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_33_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_33_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_33_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_33_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_33_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_33_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_33_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_33_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.007454401347786188f, 0.010915735736489296f, 0.025632614269852638f, 0.009299203753471375f, 0.00766778364777565f, 0.007259782869368792f, 0.008310656063258648f, 0.010255430825054646f, 0.01036777626723051f, 0.014433315955102444f, 0.008982679806649685f, 0.015431727282702923f, 0.014963959343731403f, 0.00658235140144825f, 0.006963449064642191f, 0.010992438532412052f, 0.02322710119187832f, 0.009858759120106697f, 0.010624623857438564f, 0.008736497722566128f, 0.031441815197467804f, 0.018615717068314552f, 0.0354372002184391f, 0.008715953677892685f, 0.008244507014751434f, 0.0035614557564258575f, 0.010880906134843826f, 0.026911722496151924f, 0.0095746498554945f, 0.02294747531414032f, 0.0056287553161382675f, 0.018222780898213387f);
static const ai_u16 conv2d_33_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_33_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_34_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_34_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_34_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_34_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_34_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_34_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_34_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_34_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_34_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_34_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_34_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0028486892115324736f, 0.0018338845111429691f, 0.005131160840392113f, 0.0027049279306083918f, 0.0026914330665022135f, 0.0026748660020530224f, 0.0020230773370712996f, 0.0021365031134337187f, 0.0015082346508279443f, 0.0035866983234882355f, 0.0021084256004542112f, 0.002309666480869055f, 0.002885960740968585f, 0.0014869339065626264f, 0.004009203054010868f, 0.002690204419195652f, 0.003531416179612279f, 0.002074791118502617f, 0.0033657981548458338f, 0.003547157859429717f, 0.0025702642742544413f, 0.0034240083768963814f, 0.002266682218760252f, 0.0027472754009068012f, 0.003309983992949128f, 0.0016477733151987195f, 0.0022419218439608812f, 0.002736192662268877f, 0.0016367112984880805f, 0.0024250252172350883f, 0.0022120203357189894f, 0.001964147901162505f);
static const ai_layer_format_type conv2d_34_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_36_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_36_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_36_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_36_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_36_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_36_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_36_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_36_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_36_t_in_0_fmt_scale_const_f32 = 0.07062482833862305f;
static const ai_float conv2d_36_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_36_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0016431508120149374f, 0.0019374183611944318f, 0.0007551431772299111f, 0.001840132405050099f, 0.001429908792488277f, 0.0014102946734055877f, 0.0026038987562060356f, 0.0007309470092877746f, 0.004388852044939995f, 0.002972137415781617f, 0.0009909112704917789f, 0.0005055673536844552f, 0.0018925353651866317f, 0.0005096056265756488f, 0.0024894189555197954f, 0.001193042378872633f, 0.0028979184571653605f, 0.001654326100833714f, 0.0018649061676114798f, 0.002215623389929533f, 0.0011209208751097322f, 0.0013265624875202775f, 0.003405781462788582f, 0.0012214246671646833f, 0.0025905086658895016f, 0.0020971056073904037f, 0.0033909950871020555f, 0.0024397638626396656f, 0.0014923313865438104f, 0.0010560665978118777f, 0.0010544792748987675f, 0.004119879566133022f);
static const ai_layer_format_type conv2d_36_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_37_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_37_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_37_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_37_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_37_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_37_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_37_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_37_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_37_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_37_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_37_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_37_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_37_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.016327396035194397f, 0.01345077808946371f, 0.026971222832798958f, 0.009209061041474342f, 0.01777123101055622f, 0.014180384576320648f, 0.006295288912951946f, 0.03150011599063873f, 0.004116320516914129f, 0.003814812982454896f, 0.01677081361413002f, 0.02766140177845955f, 0.008181359618902206f, 0.03262834995985031f, 0.010992804542183876f, 0.009560447186231613f, 0.005436481907963753f, 0.010186225175857544f, 0.008931178599596024f, 0.007711493875831366f, 0.0143960015848279f, 0.006229280959814787f, 0.0027165517676621675f, 0.011863714084029198f, 0.009831717237830162f, 0.006822632160037756f, 0.005009379703551531f, 0.006433477159589529f, 0.01174166053533554f, 0.011059237644076347f, 0.015506263822317123f, 0.003653803141787648f);
static const ai_u16 conv2d_37_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_37_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_38_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_38_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_38_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_38_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_38_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_38_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_38_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_38_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_38_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_38_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_38_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0036693636793643236f, 0.0032190505880862474f, 0.0029756787698715925f, 0.002648597350344062f, 0.002330201445147395f, 0.0025637212675064802f, 0.002129767555743456f, 0.0018089128425344825f, 0.0024793699849396944f, 0.0022891147527843714f, 0.00245410343632102f, 0.0024973805993795395f, 0.002999888965860009f, 0.003926554694771767f, 0.002334883203729987f, 0.0027685784734785557f, 0.002650909824296832f, 0.00237720413133502f, 0.004623072687536478f, 0.0034657262731343508f, 0.0022369634825736284f, 0.0032068996224552393f, 0.0025633564218878746f, 0.0023840991780161858f, 0.0023885811679065228f, 0.0037046861834824085f, 0.0028413834515959024f, 0.003249760251492262f, 0.00317579903639853f, 0.0032489022705703974f, 0.004913476761430502f, 0.0030930638313293457f);
static const ai_layer_format_type conv2d_38_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_40_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_40_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_40_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_40_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_40_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_40_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_40_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_40_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_40_t_in_0_fmt_scale_const_f32 = 0.0767885223031044f;
static const ai_float conv2d_40_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_40_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0030433647334575653f, 0.0023326585069298744f, 0.0017902496038004756f, 0.0015263573732227087f, 0.0007454538717865944f, 0.003348984057083726f, 0.0019852148834615946f, 0.0013989533763378859f, 0.0012551805702969432f, 0.0008880801033228636f, 0.0011992378858849406f, 0.0021589400712400675f, 0.001015135901980102f, 0.002099307021126151f, 0.0009707018616609275f, 0.0007486818358302116f, 0.002171722473576665f, 0.0017045254353433847f, 0.0012922263704240322f, 0.0012749071465805173f, 0.0019066780805587769f, 0.0018228485714644194f, 0.0014624698087573051f, 0.0012710869777947664f, 0.0010396273573860526f, 0.0018824874423444271f, 0.001649853540584445f, 0.0020859993528574705f, 0.001417031162418425f, 0.001007678685709834f, 0.0022362431045621634f, 0.003172951051965356f);
static const ai_layer_format_type conv2d_40_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_41_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_41_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_41_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_41_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_41_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_41_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_41_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_41_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_41_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_41_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_41_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_41_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_41_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003946248441934586f, 0.004731134977191687f, 0.018456850200891495f, 0.008053887635469437f, 0.02169320173561573f, 0.00493549695238471f, 0.004831703845411539f, 0.013125280849635601f, 0.016238661482930183f, 0.032984279096126556f, 0.008941810578107834f, 0.007496289908885956f, 0.0206952765583992f, 0.009573508985340595f, 0.008892327547073364f, 0.016187306493520737f, 0.00933692418038845f, 0.007671383209526539f, 0.011217606253921986f, 0.012799442745745182f, 0.007357595022767782f, 0.005673654843121767f, 0.008328522555530071f, 0.021981479600071907f, 0.010705615393817425f, 0.005434299819171429f, 0.011407558806240559f, 0.0060045900754630566f, 0.008720035664737225f, 0.01430337131023407f, 0.00947129912674427f, 0.006830753292888403f);
static const ai_u16 conv2d_41_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_41_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_42_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_42_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_42_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_42_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_42_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_42_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_42_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_42_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_42_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_42_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_42_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0036192394327372313f, 0.003918046597391367f, 0.002568185329437256f, 0.0026546455919742584f, 0.0024577639997005463f, 0.0020665007177740335f, 0.0020032194443047047f, 0.003436960745602846f, 0.0023042375687509775f, 0.003600462805479765f, 0.0021067571360617876f, 0.002451476640999317f, 0.004473917186260223f, 0.0032536496873944998f, 0.003135751700028777f, 0.00333690969273448f, 0.00157730164937675f, 0.003673018654808402f, 0.0031896806322038174f, 0.0024204039946198463f, 0.0038454569876194f, 0.002288013231009245f, 0.003237748984247446f, 0.003035220317542553f, 0.00227785250172019f, 0.0018549903761595488f, 0.0025575135368853807f, 0.0031815313268452883f, 0.0030000426340848207f, 0.0016344826435670257f, 0.004758574068546295f, 0.0017223355825990438f);
static const ai_layer_format_type conv2d_42_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_44_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_44_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_44_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_44_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_44_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_44_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_44_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_44_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_44_t_in_0_fmt_scale_const_f32 = 0.07937829941511154f;
static const ai_float conv2d_44_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_44_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.001705830218270421f, 0.0021531099919229746f, 0.001633743173442781f, 0.0017069627065211535f, 0.0018658071057870984f, 0.002081870101392269f, 0.0016920758644118905f, 0.0024880138225853443f, 0.0007958695059642196f, 0.0014533632202073932f, 0.0022643343545496464f, 0.0006375679513439536f, 0.0019343894673511386f, 0.001532816793769598f, 0.001226154388859868f, 0.0010049118427559733f, 0.0011566821485757828f, 0.0007981328526511788f, 0.0023480989038944244f, 0.0017813123995438218f, 0.0010902367066591978f, 0.0009904407197609544f, 0.0019918852485716343f, 0.0005707957316190004f, 0.001155870035290718f, 0.0006988899549469352f, 0.0013719882117584348f, 0.00246515148319304f, 0.0006987147498875856f, 0.0012486237101256847f, 0.0020093563944101334f, 0.0012453236849978566f);
static const ai_layer_format_type conv2d_44_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_45_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_45_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_45_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_45_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_45_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_45_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_45_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_45_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_45_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_45_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_45_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_45_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_45_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.00369558809325099f, 0.0074530914425849915f, 0.009815351106226444f, 0.004187701735645533f, 0.00555390864610672f, 0.0037295676302164793f, 0.009698789566755295f, 0.005437063053250313f, 0.017209898680448532f, 0.007819593884050846f, 0.005880740471184254f, 0.020061422139406204f, 0.0055500539019703865f, 0.00637391721829772f, 0.0170406736433506f, 0.00647734384983778f, 0.01269526407122612f, 0.016481634229421616f, 0.006372107192873955f, 0.007310846820473671f, 0.011327657848596573f, 0.010047072544693947f, 0.0049216789193451405f, 0.014599134214222431f, 0.010304678231477737f, 0.01629559136927128f, 0.007558773271739483f, 0.006977546494454145f, 0.020125651732087135f, 0.011153114028275013f, 0.0036880376283079386f, 0.01043656188994646f);
static const ai_u16 conv2d_45_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_45_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_46_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_46_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_46_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_46_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_46_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_46_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_46_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_46_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_46_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_46_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_46_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005839983932673931f, 0.005033514928072691f, 0.005001448560506105f, 0.004265542607754469f, 0.0014054456260055304f, 0.003334621898829937f, 0.004352632910013199f, 0.003772742347791791f, 0.004543897230178118f, 0.0031271467451006174f, 0.004848430398851633f, 0.007542884908616543f, 0.0035456218756735325f, 0.0032448668498545885f, 0.0038324370980262756f, 0.004646742716431618f, 0.0038776632864028215f, 0.004096071235835552f, 0.004732681438326836f, 0.004317683633416891f, 0.0053365034982562065f, 0.003979221452027559f, 0.006348168011754751f, 0.0030097616836428642f, 0.004480359144508839f, 0.003486820962280035f, 0.002849639393389225f, 0.002912923227995634f, 0.004436000715941191f, 0.003483132692053914f, 0.0037657609209418297f, 0.004438556265085936f);
static const ai_layer_format_type conv2d_46_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_48_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_48_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_48_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_48_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_48_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_48_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_48_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_48_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_48_t_in_0_fmt_scale_const_f32 = 0.07937829941511154f;
static const ai_float conv2d_48_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_48_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.001805282779969275f, 0.0012968702940270305f, 0.001479877857491374f, 0.0015067801577970386f, 0.0011551083298400044f, 0.0014503803104162216f, 0.0010946239344775677f, 0.001071729464456439f, 0.0007824130007065833f, 0.0011201502056792378f, 0.0018245932878926396f, 0.002805599244311452f, 0.0006847348995506763f, 0.0010347431525588036f, 0.0017054604832082987f, 0.0007838417077437043f, 0.0015054421965032816f, 0.0008954385994002223f, 0.0007429241086356342f, 0.001215119962580502f, 0.002022817963734269f, 0.0015352766495198011f, 0.0011680840980261564f, 0.0024948357604444027f, 0.0033360538072884083f, 0.0016738111153244972f, 0.001990282442420721f, 0.00116948620416224f, 0.0024604909121990204f, 0.0005294969887472689f, 0.0005674980930052698f, 0.0007875757873989642f);
static const ai_layer_format_type conv2d_48_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_49_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_49_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_49_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_49_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_49_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_49_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_49_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_49_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_49_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_49_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_49_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_49_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_49_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005721215158700943f, 0.014537813141942024f, 0.004161448683589697f, 0.006252721417695284f, 0.007108884397894144f, 0.005702420137822628f, 0.013198505155742168f, 0.012588436715304852f, 0.013067636638879776f, 0.007260224781930447f, 0.003427357180044055f, 0.0073158047161996365f, 0.008820027112960815f, 0.012640642933547497f, 0.005881019867956638f, 0.01094516459852457f, 0.005675928667187691f, 0.009547263383865356f, 0.00935107097029686f, 0.011542094871401787f, 0.008530556224286556f, 0.007013284135609865f, 0.013995111919939518f, 0.007032685447484255f, 0.00295061431825161f, 0.006129730958491564f, 0.005021676421165466f, 0.014239824377000332f, 0.004674013704061508f, 0.01810605823993683f, 0.01835743524134159f, 0.014601043425500393f);
static const ai_u16 conv2d_49_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_49_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_50_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_50_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_50_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_50_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_50_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_50_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_50_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_50_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_50_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_50_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_50_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0037629089783877134f, 0.0043198964558541775f, 0.005504433065652847f, 0.002444658661261201f, 0.0031561588402837515f, 0.005644245073199272f, 0.0041699097491800785f, 0.0032351911067962646f, 0.0036724063102155924f, 0.004450466018170118f, 0.0049558901228010654f, 0.003525771200656891f, 0.0037753479555249214f, 0.00718841003254056f, 0.004949925001710653f, 0.005754787474870682f, 0.0051071722991764545f, 0.003937623463571072f, 0.005196607671678066f, 0.003435916267335415f, 0.0049486225470900536f, 0.00433241156861186f, 0.0035076364874839783f, 0.004053534474223852f, 0.0061594764702022076f, 0.005113387014716864f, 0.006309125572443008f, 0.003727670991793275f, 0.00441376306116581f, 0.004632703959941864f, 0.004058996681123972f, 0.003636525711044669f);
static const ai_layer_format_type conv2d_50_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_52_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_52_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_52_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_52_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_52_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_52_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_52_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_52_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_52_t_in_0_fmt_scale_const_f32 = 0.09374918043613434f;
static const ai_float conv2d_52_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_52_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0013136934721842408f, 0.0009430735372006893f, 0.001428202143870294f, 0.0007437709718942642f, 0.000939700345043093f, 0.0014656140701845288f, 0.001995525322854519f, 0.0014233443653210998f, 0.0022192480973899364f, 0.0013270749477669597f, 0.0013603582046926022f, 0.001603026525117457f, 0.002117894357070327f, 0.0009905417682603002f, 0.0006881688022986054f, 0.0005955705419182777f, 0.0008006594143807888f, 0.0010861807968467474f, 0.0009223060915246606f, 0.0011980694252997637f, 0.0014074285281822085f, 0.0018394847866147757f, 0.0010452609276399016f, 0.0013236909871920943f, 0.001102143432945013f, 0.00110177556052804f, 0.0013137643691152334f, 0.0009623146615922451f, 0.0017045345157384872f, 0.0021294178441166878f, 0.0023740441538393497f, 0.0014530933694913983f);
static const ai_layer_format_type conv2d_52_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_53_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_53_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_53_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_53_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_53_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_53_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_53_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_53_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_53_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_53_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_53_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_53_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_53_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.010406083427369595f, 0.0074732485227286816f, 0.006564385257661343f, 0.020468277856707573f, 0.007821722887456417f, 0.00956456083804369f, 0.004873934201896191f, 0.008991067297756672f, 0.008287225849926472f, 0.00789101142436266f, 0.013750538229942322f, 0.005980857647955418f, 0.002810461213812232f, 0.009965891018509865f, 0.020957767963409424f, 0.014636445790529251f, 0.011726009659469128f, 0.004102597013115883f, 0.009286764077842236f, 0.007996815256774426f, 0.01112468633800745f, 0.006691962946206331f, 0.014123878441751003f, 0.00552046112716198f, 0.009409215301275253f, 0.007452787831425667f, 0.010281533002853394f, 0.006921476684510708f, 0.006120398640632629f, 0.006189952604472637f, 0.004074865952134132f, 0.0029696414712816477f);
static const ai_u16 conv2d_53_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_53_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_54_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_54_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_54_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_54_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_54_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_54_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_54_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_54_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_54_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_54_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_54_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0053887395188212395f, 0.004261562135070562f, 0.0032651955261826515f, 0.006530839949846268f, 0.005673665553331375f, 0.005043756682425737f, 0.005131048616021872f, 0.004833308048546314f, 0.004593783989548683f, 0.005852109752595425f, 0.003794253570958972f, 0.006084765773266554f, 0.004872442688792944f, 0.006989223416894674f, 0.006889081560075283f, 0.005438532214611769f, 0.007540764287114143f, 0.004395727068185806f, 0.004383742809295654f, 0.006588233634829521f, 0.005571314599364996f, 0.0070280591025948524f, 0.004642384592443705f, 0.0038723067846149206f, 0.005438760854303837f, 0.00433681346476078f, 0.0052747903391718864f, 0.0032158822286874056f, 0.004260535351932049f, 0.005374497268348932f, 0.003790229558944702f, 0.005645780824124813f);
static const ai_layer_format_type conv2d_54_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_56_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_56_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_56_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_56_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_56_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_56_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_56_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_56_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_56_t_in_0_fmt_scale_const_f32 = 0.10810770094394684f;
static const ai_float conv2d_56_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_56_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0010008226381614804f, 0.0010088784620165825f, 0.001566859195008874f, 0.002099865349009633f, 0.0008749513071961701f, 0.00044523447286337614f, 0.0005049096653237939f, 0.0011216694256290793f, 0.0003499794693198055f, 0.0015802375273779035f, 0.0006431845831684768f, 0.0007247962639667094f, 0.0011484884889796376f, 0.0006655498873442411f, 0.0016050843987613916f, 0.0005906719015911222f, 0.000658879813272506f, 0.0023697440046817064f, 0.0006908060749992728f, 0.0013629517052322626f, 0.00047129802987910807f, 0.001629556529223919f, 0.0009627965628169477f, 0.0013517680345103145f, 0.0010857124580070376f, 0.0008888127049431205f, 0.0003413337399251759f, 0.0006181938224472106f, 0.0005362849915400147f, 0.0005507906898856163f, 0.0007123098475858569f, 0.0014796822797507048f);
static const ai_layer_format_type conv2d_56_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_57_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_57_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_57_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_57_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_57_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_57_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_57_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_57_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_57_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_57_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_57_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_57_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_57_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005511566065251827f, 0.0058832596987485886f, 0.007757478393614292f, 0.005066690035164356f, 0.007707301061600447f, 0.008660446852445602f, 0.012695231474936008f, 0.005041731055825949f, 0.00909376610070467f, 0.00882391631603241f, 0.01525231171399355f, 0.013767640106379986f, 0.008954592049121857f, 0.011944031342864037f, 0.009880062192678452f, 0.011489804834127426f, 0.017322413623332977f, 0.0038592014461755753f, 0.010647745802998543f, 0.010061249136924744f, 0.02069217897951603f, 0.00694293575361371f, 0.00839225109666586f, 0.006553123705089092f, 0.008568798191845417f, 0.006256681866943836f, 0.02171347104012966f, 0.014124625362455845f, 0.01013969723135233f, 0.008567200042307377f, 0.0046805948950350285f, 0.008601333945989609f);
static const ai_u16 conv2d_57_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_57_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_58_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_58_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_58_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_58_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_58_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_58_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_58_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_58_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_58_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_58_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_58_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004236988257616758f, 0.0070417290553450584f, 0.0065225460566580296f, 0.00563057279214263f, 0.006090465001761913f, 0.005284841638058424f, 0.005358802620321512f, 0.007357815746217966f, 0.005509037524461746f, 0.004734651651233435f, 0.00586842792108655f, 0.005619687493890524f, 0.005228203721344471f, 0.004666527733206749f, 0.005137258674949408f, 0.00494465883821249f, 0.005804690066725016f, 0.004666253458708525f, 0.0059881960041821f, 0.004588519223034382f, 0.0035343861673027277f, 0.004263996612280607f, 0.005864799953997135f, 0.0042579094879329205f, 0.0067166597582399845f, 0.006176047958433628f, 0.007244954816997051f, 0.007934316992759705f, 0.006034966558218002f, 0.006445594597607851f, 0.0067423558793962f, 0.00495566101744771f);
static const ai_layer_format_type conv2d_58_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;



static const ai_u16 conv2d_62_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_62_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_62_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_62_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_62_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_62_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_62_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_62_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_62_t_in_0_fmt_scale_const_f32 = 0.12131952494382858f;
static const ai_float conv2d_62_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_62_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0014017961220815778f, 0.0013340719742700458f, 0.0022303927689790726f, 0.000922252656891942f, 0.0007541124941781163f, 0.0002244484203401953f, 0.000550214434042573f, 0.001046928227879107f, 0.0015486849006265402f, 0.0009317987132817507f, 0.0006448549684137106f, 0.00034552370198071003f, 0.0015784520655870438f, 0.0012160170590505004f, 0.0005749824340455234f, 0.0011507805902510881f, 0.0015774369239807129f, 0.0008253937121480703f, 0.0008747369865886867f, 0.001067178207449615f, 0.00040578702464699745f, 0.0009374790824949741f, 0.0016916011227294803f, 0.00019336451077833772f, 0.0008174099493771791f, 0.0009114057756960392f, 0.0010964135872200131f, 0.0015045299660414457f, 0.0004618618404492736f, 0.0001643352588871494f, 0.0003387482138350606f, 0.0008743669604882598f, 0.0008681238396093249f, 0.001173518132418394f, 0.0013788407668471336f, 0.0012052820529788733f, 0.0014080058317631483f, 0.0009220655192621052f, 0.0009391095954924822f, 0.0010540734510868788f, 0.0014224514598026872f, 0.00019098061602562666f, 0.001049922895617783f, 0.0008897118386812508f, 0.0012006137985736132f, 0.000823616108391434f, 0.0009423067676834762f, 0.001435920363292098f, 0.0006283946568146348f, 0.0016379152657464147f, 0.0012149654794484377f, 0.0004271219368092716f, 0.0005186265334486961f, 0.001143802423030138f, 0.0002377880591666326f, 0.0005223362823016942f, 0.001234566792845726f, 0.0007591384928673506f, 0.0006269705481827259f, 0.0006677586352452636f, 0.0007373645785264671f, 0.000677670119330287f, 0.0012915836414322257f, 0.0009115671855397522f);
static const ai_layer_format_type conv2d_62_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_63_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_63_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_63_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_63_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_63_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_63_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_63_l_stride_1_const_u16 = 2;
static const ai_u16 conv2d_63_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_63_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_63_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_63_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_63_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_63_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0025013000704348087f, 0.002041522180661559f, 0.0022155458573251963f, 0.003131963312625885f, 0.0033039492554962635f, 0.018560847267508507f, 0.011235936544835567f, 0.002331889234483242f, 0.002271436620503664f, 0.0036289365962147713f, 0.010508779436349869f, 0.010930106975138187f, 0.005650102626532316f, 0.00280301203019917f, 0.002876669866964221f, 0.003886388847604394f, 0.002995413728058338f, 0.0027795161586254835f, 0.0031574799213558435f, 0.004592823330312967f, 0.013680534437298775f, 0.0030752276070415974f, 0.00527340080589056f, 0.010274570435285568f, 0.0027263674419373274f, 0.003175972495228052f, 0.0023041386157274246f, 0.0028463476337492466f, 0.004944271873682737f, 0.012034380808472633f, 0.00536889024078846f, 0.0042127398774027824f, 0.002145998179912567f, 0.0025253298226743937f, 0.002628803253173828f, 0.0036540597211569548f, 0.0027013642247766256f, 0.0030752939637750387f, 0.003272088011726737f, 0.003638781839981675f, 0.0029963478446006775f, 0.014112620614469051f, 0.004902977496385574f, 0.003364184871315956f, 0.0031938303727656603f, 0.0014424488181248307f, 0.002569194883108139f, 0.0019815422128885984f, 0.010783028788864613f, 0.004779518116265535f, 0.0023911313619464636f, 0.007310117594897747f, 0.004791406914591789f, 0.0031582550145685673f, 0.0095748882740736f, 0.004310585558414459f, 0.002643152605742216f, 0.007893456146121025f, 0.0034307476598769426f, 0.003658941248431802f, 0.0036594581324607134f, 0.01228043157607317f, 0.003317390102893114f, 0.0020178703125566244f);
static const ai_u16 conv2d_63_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_63_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_64_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_64_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_64_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_64_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_64_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_64_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_64_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_64_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_64_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_64_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_64_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0026159074623137712f, 0.0029652961529791355f, 0.0025979510974138975f, 0.0032358942553400993f, 0.0035922566894441843f, 0.0020408472046256065f, 0.003191242227330804f, 0.003645125776529312f, 0.003184378845617175f, 0.0024294282775372267f, 0.0020133117213845253f, 0.0028728803154081106f, 0.0030901103746145964f, 0.006507294252514839f, 0.006586657837033272f, 0.0028201723471283913f, 0.003604062832891941f, 0.0012915236875414848f, 0.0037281373515725136f, 0.002713498193770647f, 0.0034794730599969625f, 0.0057273199781775475f, 0.004283489193767309f, 0.002267709467560053f, 0.00410921685397625f, 0.004544555209577084f, 0.003480001352727413f, 0.0030241012573242188f, 0.0031666425056755543f, 0.004783445503562689f, 0.00366118922829628f, 0.0035069454461336136f, 0.0038320235908031464f, 0.003399468492716551f, 0.0029841416981071234f, 0.0045500644482672215f, 0.0028260163962841034f, 0.004603956826031208f, 0.004809988662600517f, 0.003691327292472124f, 0.004312585573643446f, 0.0034762516152113676f, 0.0029179949779063463f, 0.0040756938979029655f, 0.004467072896659374f, 0.0015662790974602103f, 0.0023729242384433746f, 0.0047275833785533905f, 0.0029631881043314934f, 0.0030207100789994f, 0.0022915734443813562f, 0.0026419612113386393f, 0.003436981001868844f, 0.004109347239136696f, 0.004547532182186842f, 0.003413901664316654f, 0.003655150765553117f, 0.002054831711575389f, 0.0016880843322724104f, 0.003517759498208761f, 0.006623952649533749f, 0.002638345817103982f, 0.004283496178686619f, 0.0020947069860994816f, 0.0032212436199188232f, 0.003662716830149293f, 0.002344036241993308f, 0.003968989476561546f, 0.003026847029104829f, 0.0032349545508623123f, 0.004570553544908762f, 0.0030904305167496204f, 0.0022422331385314465f, 0.003777584293857217f, 0.003543452126905322f, 0.0034698816016316414f, 0.0016046592500060797f, 0.005287265405058861f, 0.0029373110737651587f, 0.0037771521601825953f, 0.002269638702273369f, 0.004375846590846777f, 0.003063378157094121f, 0.0038936480414122343f, 0.003104537958279252f, 0.002906502690166235f, 0.003185242647305131f, 0.0060121468268334866f, 0.0029797155875712633f, 0.0033713867887854576f, 0.0017739908071234822f, 0.0021635463926941156f, 0.002799028530716896f, 0.004024052526801825f, 0.002540278248488903f, 0.002138239797204733f, 0.0035867549013346434f, 0.004519451875239611f, 0.0024017931427806616f, 0.002250012708827853f, 0.002812574850395322f, 0.003775731660425663f, 0.00319535075686872f, 0.003789826761931181f, 0.004610465839505196f, 0.004431037697941065f, 0.003759505692869425f, 0.00329021573998034f, 0.005064843222498894f, 0.0031488966196775436f, 0.0025818271096795797f, 0.0027524379547685385f, 0.002405179664492607f, 0.003730607684701681f, 0.003564756829291582f, 0.003910671453922987f, 0.0035328043159097433f, 0.004299332853406668f, 0.0029536026995629072f, 0.0052717761136591434f, 0.006141684949398041f, 0.0032561481930315495f, 0.004179544281214476f, 0.005201540421694517f, 0.0034266209695488214f, 0.0026248993817716837f, 0.0025831267703324556f, 0.003263351507484913f);
static const ai_layer_format_type conv2d_64_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_102_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_102_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_102_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_102_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_102_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_102_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_102_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_102_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_102_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_102_t_out_0_fmt_scale_const_f32 = 0.1252027153968811f;
static const ai_float conv2d_102_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004291405435651541f, 0.0031262626871466637f, 0.002436869777739048f, 0.003630796680226922f, 0.0038299530278891325f, 0.0026896516792476177f, 0.0035828540567308664f, 0.002425334183499217f, 0.0021798727102577686f, 0.0022079464979469776f, 0.0037232220638543367f, 0.004183485172688961f, 0.0029870911967009306f, 0.0029625871684402227f, 0.002024592598900199f, 0.005290709901601076f, 0.003323699114844203f, 0.0025202189572155476f, 0.00332161714322865f, 0.005720055662095547f, 0.0034844300244003534f, 0.004793817643076181f, 0.0022707334719598293f, 0.0034511599224060774f, 0.003409105818718672f, 0.006296508479863405f, 0.002952561480924487f, 0.0033800730016082525f, 0.002370852744206786f, 0.001806633430533111f, 0.0030922014266252518f, 0.003129278775304556f, 0.0018179381731897593f, 0.002210794249549508f, 0.002013587858527899f, 0.0029896977357566357f, 0.0036610702518373728f, 0.003397985128685832f, 0.0022757812403142452f, 0.004054911434650421f, 0.0035178647376596928f, 0.004673261195421219f, 0.002552734687924385f, 0.0022737544495612383f, 0.005332688335329294f, 0.0021116742864251137f, 0.0026971111074090004f, 0.0037570735439658165f, 0.004405163694173098f, 0.003722890978679061f, 0.002926042303442955f, 0.002776704728603363f, 0.005122922360897064f, 0.0023413829039782286f, 0.0023349649272859097f, 0.00388410035520792f, 0.0031875004060566425f, 0.0035022590309381485f, 0.0023748569656163454f, 0.0024447289761155844f, 0.004343282897025347f, 0.003823509206995368f, 0.002533889841288328f, 0.003445919370278716f);
static const ai_layer_format_type conv2d_102_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_65_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_65_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_65_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_65_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_65_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_65_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_65_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_65_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_65_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_65_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_65_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.000820364395622164f, 0.0015008158516138792f, 0.0012827860191464424f, 0.0016186214052140713f, 0.0010450278641656041f, 0.001013313070870936f, 0.000792732578702271f, 0.0007840694743208587f, 0.001169542782008648f, 0.0008493747445754707f, 0.0008708366076461971f, 0.0007377918227575719f, 0.001772451214492321f, 0.0011097455862909555f, 0.0008596064290031791f, 0.0016201159451156855f, 0.001349812257103622f, 0.0012351078912615776f, 0.0013117262860760093f, 0.0010123399551957846f, 0.0011585549218580127f, 0.0011368675623089075f, 0.0008718040189705789f, 0.0016304634045809507f, 0.0010961064836010337f, 0.0006705588893964887f, 0.001337152672931552f, 0.001414066762663424f, 0.0012514923000708222f, 0.0012371266493573785f, 0.0011223340407013893f, 0.0017206589691340923f, 0.0010993184987455606f, 0.0012434012023732066f, 0.0007962470408529043f, 0.0008469645399600267f, 0.001005318365059793f, 0.0011309569235891104f, 0.001051215105690062f, 0.0013717847177758813f, 0.0008756891475059092f, 0.0017211795784533024f, 0.001550676766782999f, 0.0013409835519269109f, 0.001217352575622499f, 0.0019968643318861723f, 0.0010449254186823964f, 0.0009825644083321095f, 0.001834200113080442f, 0.0011473532067611814f, 0.001586439087986946f, 0.0017556530656293035f, 0.0013239611871540546f, 0.0010266602039337158f, 0.0012400433188304305f, 0.001281633274629712f, 0.0006990975816734135f, 0.0007416162989102304f, 0.00215478939935565f, 0.001038215821608901f, 0.0007147740107029676f, 0.001194434124045074f, 0.0014415016630664468f, 0.0015601713676005602f);
static const ai_layer_format_type conv2d_65_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_66_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_66_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_66_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_66_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_66_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_66_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_66_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_66_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_66_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_66_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_66_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002023093868046999f, 0.0014324927469715476f, 0.0009308679145760834f, 0.002227290067821741f, 0.0013283798471093178f, 0.001482854480855167f, 0.0013798028230667114f, 0.0005789746646769345f, 0.0008875331259332597f, 0.002293152268975973f, 0.001606467179954052f, 0.0014871866442263126f, 0.0008297664462588727f, 0.001180264982394874f, 0.0020818780176341534f, 0.0009782223496586084f, 0.0014436772326007485f, 0.0011741729686036706f, 0.0014814152382314205f, 0.002489751670509577f, 0.003983401693403721f, 0.0007206014706753194f, 0.000831297948025167f, 0.0016145644476637244f, 0.0010919123888015747f, 0.0011620104778558016f, 0.003187346737831831f, 0.0015874517848715186f, 0.0030711572617292404f, 0.0011982431169599295f, 0.0018073258688673377f, 0.0014266070211306214f, 0.0015634306473657489f, 0.0019061682978644967f, 0.0017895986093208194f, 0.001986128743737936f, 0.002444771584123373f, 0.002134020207449794f, 0.001186623121611774f, 0.001660105655901134f, 0.001282277749851346f, 0.001032780040986836f, 0.0012088546063750982f, 0.004290070850402117f, 0.0015453610103577375f, 0.001746390014886856f, 0.001668499200604856f, 0.0027363875415176153f, 0.0010998377110809088f, 0.001534772221930325f, 0.0012902787420898676f, 0.0005076569505035877f, 0.0018537236610427499f, 0.0016748213674873114f, 0.0016386514762416482f, 0.001836501876823604f, 0.0019951798021793365f, 0.0010071800788864493f, 0.0022717975080013275f, 0.001368489465676248f, 0.0017149444902315736f, 0.0007012874120846391f, 0.002358698984608054f, 0.0019978254567831755f);
static const ai_layer_format_type conv2d_66_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_67_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_67_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_67_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_67_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_67_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_67_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_67_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_67_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_67_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_67_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_67_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_67_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_67_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.007479648571461439f, 0.021416351199150085f, 0.024127617478370667f, 0.008743355050683022f, 0.01623302511870861f, 0.00922667607665062f, 0.014989903196692467f, 0.03139779716730118f, 0.031561922281980515f, 0.007311547640711069f, 0.010647485964000225f, 0.010270561091601849f, 0.019709933549165726f, 0.017411135137081146f, 0.02203717827796936f, 0.010487900115549564f, 0.019292401149868965f, 0.011236759833991528f, 0.018219267949461937f, 0.004642230924218893f, 0.010904690250754356f, 0.03160502761602402f, 0.013548003509640694f, 0.01834152825176716f, 0.021696433424949646f, 0.010886230506002903f, 0.007844006642699242f, 0.005734867881983519f, 0.006563030183315277f, 0.010837291367352009f, 0.008517797105014324f, 0.01660558208823204f, 0.013774526305496693f, 0.006504009012132883f, 0.010588079690933228f, 0.01072260458022356f, 0.0055455416440963745f, 0.007851779460906982f, 0.02294483594596386f, 0.02086036466062069f, 0.009560659527778625f, 0.014603937044739723f, 0.020716382190585136f, 0.002647111192345619f, 0.013908357359468937f, 0.009228560142219067f, 0.018347568809986115f, 0.0036533495876938105f, 0.016325196251273155f, 0.018849950283765793f, 0.017963286489248276f, 0.02277536690235138f, 0.011344225145876408f, 0.00513679813593626f, 0.023488489910960197f, 0.004595011007040739f, 0.017965245991945267f, 0.011217602528631687f, 0.006558037828654051f, 0.014173204079270363f, 0.01243449468165636f, 0.02077244594693184f, 0.010816952213644981f, 0.012916212901473045f);
static const ai_u16 conv2d_67_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_67_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_68_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_68_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_68_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_68_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_68_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_68_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_68_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_68_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_68_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_68_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_68_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0035430092830210924f, 0.0017619525315240026f, 0.0022288861218839884f, 0.0017978770192712545f, 0.0020609733182936907f, 0.0029624176677316427f, 0.0016714854864403605f, 0.0018880581483244896f, 0.001723921624943614f, 0.0010198141681030393f, 0.0027889551129192114f, 0.002493583597242832f, 0.0025312036741524935f, 0.0016199081437662244f, 0.001286660204641521f, 0.0020515911746770144f, 0.0017281920881941915f, 0.0023226889315992594f, 0.0036664213985204697f, 0.0030920421704649925f, 0.002129441360011697f, 0.0014397928025573492f, 0.0012026684125885367f, 0.002385323867201805f, 0.002513249171897769f, 0.0023689395748078823f, 0.004828156437724829f, 0.00143329962156713f, 0.0021685592364519835f, 0.0015946495113894343f, 0.0019534011371433735f, 0.0011263062478974462f, 0.00492417486384511f, 0.004193855449557304f, 0.001666347379796207f, 0.0017855898477137089f, 0.0022738738916814327f, 0.002153090201318264f, 0.004091158043593168f, 0.001477606245316565f, 0.0014809812419116497f, 0.0017947214655578136f, 0.005534987896680832f, 0.0022006358485668898f, 0.0021606904920190573f, 0.0023541294503957033f, 0.002373179653659463f, 0.0026551042683422565f, 0.0019337483681738377f, 0.002489455509930849f, 0.002540789544582367f, 0.0016687515890225768f, 0.002980914432555437f, 0.0014803812373429537f, 0.0028029875829815865f, 0.0020365349482744932f, 0.0017967016901820898f, 0.003173032309859991f, 0.001630111481063068f, 0.0016816812567412853f, 0.002049645408987999f, 0.0020319425966590643f, 0.004483718890696764f, 0.001819672528654337f);
static const ai_layer_format_type conv2d_68_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_70_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_70_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_70_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_70_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_70_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_70_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_70_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_70_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_70_t_in_0_fmt_scale_const_f32 = 0.03418624773621559f;
static const ai_float conv2d_70_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_70_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0033412675838917494f, 0.0008837856585159898f, 0.0006113480776548386f, 0.001478164573200047f, 0.0036867025773972273f, 0.0017927602166309953f, 0.002924686996266246f, 0.0014085823204368353f, 0.0008063723216764629f, 0.0008458744850941002f, 0.0016738626873120666f, 0.001257122727110982f, 0.002158553572371602f, 0.0010396330617368221f, 0.0024350197054445744f, 0.0013419409515336156f, 0.0019472871208563447f, 0.0005718781612813473f, 0.002479155082255602f, 0.0008125689346343279f, 0.0025704745203256607f, 0.0028980462811887264f, 0.001005617086775601f, 0.0024367468431591988f, 0.0029049674049019814f, 0.0012047755299136043f, 0.0014597815461456776f, 0.00170545291621238f, 0.002733632456511259f, 0.0038332263939082623f, 0.0008376793703064322f, 0.001909109065309167f, 0.0008856581407599151f, 0.00324460887350142f, 0.004334408789873123f, 0.002978422213345766f, 0.0015672066947445273f, 0.0011015699710696936f, 0.002111257752403617f, 0.0014562546275556087f, 0.0033714608289301395f, 0.0017100569093599916f, 0.0029090018942952156f, 0.0007036761962808669f, 0.0033631145488470793f, 0.003194318851456046f, 0.0030789305455982685f, 0.0025809532962739468f, 0.0020666392520070076f, 0.0032988383900374174f, 0.0012993189739063382f, 0.0022730568889528513f, 0.004354970064014196f, 0.0010578740620985627f, 0.0017525790026411414f, 0.0026159072294831276f, 0.0014092230703681707f, 0.0030372263863682747f, 0.0014049616875126958f, 0.00112436106428504f, 0.003646381199359894f, 0.001931842532940209f, 0.001777216442860663f, 0.0010027422104030848f);
static const ai_layer_format_type conv2d_70_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_71_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_71_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_71_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_71_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_71_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_71_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_71_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_71_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_71_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_71_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_71_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_71_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_71_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0051217591390013695f, 0.015426031313836575f, 0.021668996661901474f, 0.013185568153858185f, 0.006415474694222212f, 0.006736896000802517f, 0.0051442463882267475f, 0.01075781974941492f, 0.016879161819815636f, 0.02855846658349037f, 0.015100388787686825f, 0.010479873977601528f, 0.00697907991707325f, 0.013241865672171116f, 0.011293994262814522f, 0.020390858873724937f, 0.006189717911183834f, 0.027915164828300476f, 0.015533467754721642f, 0.01631513237953186f, 0.006160997319966555f, 0.010808024555444717f, 0.013863389380276203f, 0.007597715128213167f, 0.003359808586537838f, 0.014905759133398533f, 0.012976466678082943f, 0.012529725208878517f, 0.00974706094712019f, 0.005326138809323311f, 0.014857230708003044f, 0.006874120328575373f, 0.009301363490521908f, 0.007748115807771683f, 0.0022246825974434614f, 0.004587952047586441f, 0.009232936426997185f, 0.011363537050783634f, 0.0066009750589728355f, 0.014142533764243126f, 0.006176942493766546f, 0.009454973042011261f, 0.007305553648620844f, 0.027485545724630356f, 0.010226685553789139f, 0.005380637012422085f, 0.007496284786611795f, 0.010222072713077068f, 0.012247594073414803f, 0.005848863162100315f, 0.011884812265634537f, 0.010665584355592728f, 0.005328362341970205f, 0.01058894768357277f, 0.008034602738916874f, 0.005802563391625881f, 0.014000233262777328f, 0.004787537269294262f, 0.0069871507585048676f, 0.01209305226802826f, 0.008008360862731934f, 0.007772219367325306f, 0.010977331548929214f, 0.01688835397362709f);
static const ai_u16 conv2d_71_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_71_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_72_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_72_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_72_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_72_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_72_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_72_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_72_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_72_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_72_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_72_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_72_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002276048297062516f, 0.0018793439958244562f, 0.0027115088887512684f, 0.0022383902687579393f, 0.0021060588769614697f, 0.001485956716351211f, 0.00214163726195693f, 0.0028476000297814608f, 0.0020599651616066694f, 0.0023507156874984503f, 0.0024954318068921566f, 0.001607941696420312f, 0.0013389260275289416f, 0.0021437949035316706f, 0.002131120767444372f, 0.002749365521594882f, 0.0016575201880186796f, 0.0019153322791680694f, 0.0019348564092069864f, 0.0027457468677312136f, 0.0017584235174581409f, 0.002023176057264209f, 0.0018829616019502282f, 0.0017028405563905835f, 0.0020024594850838184f, 0.0022853531409054995f, 0.0018257105257362127f, 0.00276736356317997f, 0.004163987934589386f, 0.0016931116115301847f, 0.002287595998495817f, 0.0021602364722639322f, 0.002569143893197179f, 0.001988005358725786f, 0.002334205200895667f, 0.0023289399687200785f, 0.002389326924458146f, 0.0022781682200729847f, 0.0030460271518677473f, 0.0019289992051199079f, 0.0025082132779061794f, 0.0020516125950962305f, 0.001919188187457621f, 0.0018208761466667056f, 0.002031985903158784f, 0.00283226789906621f, 0.0019195002969354391f, 0.0017001985106617212f, 0.001263037440367043f, 0.0014601029688492417f, 0.0023064613342285156f, 0.0018201414495706558f, 0.001911731087602675f, 0.0014320972841233015f, 0.0013726393226534128f, 0.001886093057692051f, 0.0019517497858032584f, 0.0027576698921620846f, 0.001996555831283331f, 0.0021327249705791473f, 0.0015795736107975245f, 0.0014832087326794863f, 0.002916643861681223f, 0.002025919035077095f);
static const ai_layer_format_type conv2d_72_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_74_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_74_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_74_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_74_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_74_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_74_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_74_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_74_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_74_t_in_0_fmt_scale_const_f32 = 0.043457992374897f;
static const ai_float conv2d_74_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_74_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003291096305474639f, 0.002345810178667307f, 0.002653914736583829f, 0.0008707162924110889f, 0.0009825215674936771f, 0.0010189581662416458f, 0.002045687986537814f, 0.003009519772604108f, 0.0013671237975358963f, 0.002069167559966445f, 0.0016935605090111494f, 0.0011520101688802242f, 0.00353229814209044f, 0.0015169967664405704f, 0.0012869592756032944f, 0.001099499175325036f, 0.0008386265253648162f, 0.0016546075930818915f, 0.00129854551050812f, 0.0023417756892740726f, 0.002840631175786257f, 0.0029725609347224236f, 0.0007374325068667531f, 0.0013005685759708285f, 0.0018303090473636985f, 0.0019916309975087643f, 0.0017167471814900637f, 0.0009494528640061617f, 0.005216625984758139f, 0.0009925374761223793f, 0.002242929069325328f, 0.0020075798965990543f, 0.002190749393776059f, 0.0008224642369896173f, 0.002280946122482419f, 0.0012039494467899203f, 0.0026009539142251015f, 0.002208658726885915f, 0.0015455158427357674f, 0.0009405275923199952f, 0.001266064471565187f, 0.0037711295299232006f, 0.0007391356048174202f, 0.0020662876777350903f, 0.003451827447861433f, 0.002188136102631688f, 0.0013457051245495677f, 0.002292276592925191f, 0.0022193400654941797f, 0.0024280117359012365f, 0.0036004437133669853f, 0.00362626020796597f, 0.0028525914531201124f, 0.0039004897698760033f, 0.0012959736632183194f, 0.0009826760506257415f, 0.0015313985059037805f, 0.0024985375348478556f, 0.0015610860427841544f, 0.0008018723456189036f, 0.0017346478998661041f, 0.005599741358309984f, 0.0021768196020275354f, 0.0014474567724391818f);
static const ai_layer_format_type conv2d_74_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_75_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_75_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_75_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_75_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_75_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_75_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_75_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_75_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_75_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_75_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_75_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_75_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_75_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005178040824830532f, 0.004555867053568363f, 0.00942882988601923f, 0.012977560050785542f, 0.00978527870029211f, 0.012149862945079803f, 0.0055600423365831375f, 0.004184863064438105f, 0.010633907280862331f, 0.008251648396253586f, 0.006107422988861799f, 0.00977677758783102f, 0.006827020552009344f, 0.008982669562101364f, 0.013930953107774258f, 0.01739487424492836f, 0.021348917856812477f, 0.010313593782484531f, 0.016271676868200302f, 0.004628061782568693f, 0.00980435125529766f, 0.006227661389857531f, 0.015045412816107273f, 0.0097574507817626f, 0.004471701569855213f, 0.015614061616361141f, 0.012144789099693298f, 0.00952739268541336f, 0.003939290530979633f, 0.018219266086816788f, 0.008960098959505558f, 0.0076795234344899654f, 0.004832395352423191f, 0.020797021687030792f, 0.00662937993183732f, 0.01475396379828453f, 0.0072894529439508915f, 0.009972159750759602f, 0.009801491163671017f, 0.012028330937027931f, 0.006807836703956127f, 0.00381799740716815f, 0.02189093641936779f, 0.012648552656173706f, 0.003597649047151208f, 0.008680136874318123f, 0.008048160001635551f, 0.012318916618824005f, 0.008422723971307278f, 0.00943196751177311f, 0.003669546917080879f, 0.002541531343013048f, 0.006246162578463554f, 0.002841820940375328f, 0.013969697058200836f, 0.012976162135601044f, 0.007468244526535273f, 0.0057528456673026085f, 0.008327830582857132f, 0.019318802282214165f, 0.007259582169353962f, 0.005210335366427898f, 0.005820275284349918f, 0.011869569309055805f);
static const ai_u16 conv2d_75_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_75_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_76_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_76_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_76_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_76_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_76_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_76_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_76_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_76_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_76_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_76_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_76_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002421892713755369f, 0.0017828801646828651f, 0.0021049093920737505f, 0.0034259327221661806f, 0.003268980188295245f, 0.001927748671732843f, 0.0023806828539818525f, 0.0032701492309570312f, 0.0022835140116512775f, 0.002992254449054599f, 0.0027657963801175356f, 0.001428644172847271f, 0.0020200167782604694f, 0.0024835290387272835f, 0.0026478569488972425f, 0.0025810240767896175f, 0.0012949887895956635f, 0.0026991884224116802f, 0.0017385337268933654f, 0.003323707962408662f, 0.003134199185296893f, 0.0017310769762843847f, 0.00240597827360034f, 0.0021975934505462646f, 0.001945733791217208f, 0.0015429295599460602f, 0.003230468137189746f, 0.0017561058048158884f, 0.002619178732857108f, 0.0017794022569432855f, 0.003063090145587921f, 0.0031312897335737944f, 0.003680782625451684f, 0.0023466190323233604f, 0.003142440924420953f, 0.003159679239615798f, 0.0018212890718132257f, 0.002638282487168908f, 0.002100211102515459f, 0.002197776921093464f, 0.002823535818606615f, 0.0021045429166406393f, 0.0038300121668726206f, 0.0017901164246723056f, 0.00180042686406523f, 0.0017102519050240517f, 0.0033614865969866514f, 0.002400532830506563f, 0.003033459885045886f, 0.0016602094983682036f, 0.002155324211344123f, 0.0027388182934373617f, 0.003393612103536725f, 0.003541903803125024f, 0.0037897611036896706f, 0.0018643339863047004f, 0.002741499338299036f, 0.0023144721053540707f, 0.0012431383365765214f, 0.0018349726451560855f, 0.0025097590405493975f, 0.0017754945438355207f, 0.003436504863202572f, 0.002386862877756357f);
static const ai_layer_format_type conv2d_76_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_78_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_78_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_78_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_78_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_78_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_78_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_78_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_78_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_78_t_in_0_fmt_scale_const_f32 = 0.05783332139253616f;
static const ai_float conv2d_78_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_78_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002033153548836708f, 0.0021833067294210196f, 0.0013796957209706306f, 0.0027028012555092573f, 0.0007878278847783804f, 0.002041619038209319f, 0.0020256624557077885f, 0.001605429919436574f, 0.0011851463932543993f, 0.002494314219802618f, 0.0018145524663850665f, 0.0010240806732326746f, 0.002983263460919261f, 0.0011838274076581001f, 0.001450256328098476f, 0.0026429821737110615f, 0.0016098425257951021f, 0.0019157620845362544f, 0.0006997871678322554f, 0.002757942071184516f, 0.001070557744242251f, 0.002369596855714917f, 0.0010594283230602741f, 0.001872528693638742f, 0.0024748528376221657f, 0.0019239577231928706f, 0.0005819344660267234f, 0.0020945805590599775f, 0.002025858499109745f, 0.0017147214384749532f, 0.0008068051538430154f, 0.0020912280306220055f, 0.0014206747291609645f, 0.001020544208586216f, 0.0020022729877382517f, 0.0013140017399564385f, 0.0007898978074081242f, 0.001522550592198968f, 0.00136206962633878f, 0.0033859219402074814f, 0.0024738884530961514f, 0.0017912561306729913f, 0.002454058500006795f, 0.002931347582489252f, 0.0018746093846857548f, 0.0018676359904929996f, 0.002441886579617858f, 0.0016043504001572728f, 0.001628675265237689f, 0.0011039007222279906f, 0.0011539470870047808f, 0.002632460556924343f, 0.0012866436736658216f, 0.0026027217973023653f, 0.003902845084667206f, 0.0021415858063846827f, 0.0017875204794108868f, 0.0008699617465026677f, 0.0018290348816663027f, 0.0031725773587822914f, 0.0033234343864023685f, 0.0020882305689156055f, 0.0023770725820213556f, 0.002682984108105302f);
static const ai_layer_format_type conv2d_78_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_79_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_79_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_79_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_79_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_79_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_79_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_79_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_79_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_79_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_79_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_79_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_79_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_79_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.007609380409121513f, 0.003488079644739628f, 0.012730229645967484f, 0.0047433325089514256f, 0.010776118375360966f, 0.006031871307641268f, 0.006477495189756155f, 0.006334556266665459f, 0.01582891307771206f, 0.006050802301615477f, 0.005155059974640608f, 0.012633555568754673f, 0.00495121069252491f, 0.010177714750170708f, 0.012664923444390297f, 0.007425837684422731f, 0.013286561705172062f, 0.006865970324724913f, 0.016385924071073532f, 0.007122853770852089f, 0.014065641909837723f, 0.004448405001312494f, 0.007063842844218016f, 0.007231173571199179f, 0.003112672595307231f, 0.007856753654778004f, 0.01886756345629692f, 0.0077550578862428665f, 0.0036691632121801376f, 0.006672365590929985f, 0.023076584562659264f, 0.006738419644534588f, 0.01614897884428501f, 0.013433387503027916f, 0.008140388876199722f, 0.014840250834822655f, 0.011782541871070862f, 0.011484699323773384f, 0.006398286670446396f, 0.004257832653820515f, 0.0022410431411117315f, 0.009115401655435562f, 0.005073795095086098f, 0.002404182218015194f, 0.011613607406616211f, 0.009905703365802765f, 0.005080613307654858f, 0.0067194546572864056f, 0.009450547397136688f, 0.008565488271415234f, 0.012546921148896217f, 0.0077614933252334595f, 0.00850867759436369f, 0.004957950673997402f, 0.002343230415135622f, 0.004070685710757971f, 0.008654247038066387f, 0.011313141323626041f, 0.007054596673697233f, 0.003926772158592939f, 0.005775202065706253f, 0.006789977662265301f, 0.006348943803459406f, 0.004049060866236687f);
static const ai_u16 conv2d_79_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_79_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_80_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_80_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_80_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_80_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_80_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_80_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_80_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_80_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_80_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_80_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_80_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003141467459499836f, 0.002841097069904208f, 0.002941157203167677f, 0.003068165387958288f, 0.003345360280945897f, 0.0035493550822138786f, 0.0020924473647028208f, 0.0042560286819934845f, 0.0016124257817864418f, 0.003207955975085497f, 0.0029890169389545918f, 0.0029989462345838547f, 0.002982168458402157f, 0.003714015707373619f, 0.002454787492752075f, 0.0033424105495214462f, 0.0027866477612406015f, 0.0017730091931298375f, 0.0030208516400307417f, 0.00231152237392962f, 0.0017700310563668609f, 0.003002213779836893f, 0.002867672359570861f, 0.0029439583886414766f, 0.0026746501680463552f, 0.002430705586448312f, 0.0021423606667667627f, 0.00225464696995914f, 0.0030834991484880447f, 0.002995456103235483f, 0.004195608664304018f, 0.002764709759503603f, 0.002679278841242194f, 0.004117235541343689f, 0.003602447919547558f, 0.0029743709601461887f, 0.003620198694989085f, 0.0026914281770586967f, 0.002600729698315263f, 0.0021407746244221926f, 0.004539386369287968f, 0.0028411096427589655f, 0.0029345739167183638f, 0.003131448058411479f, 0.002190205967053771f, 0.002701082732528448f, 0.0031421876046806574f, 0.002247717697173357f, 0.003336218884214759f, 0.0038792365230619907f, 0.003159306710585952f, 0.0032007757108658552f, 0.0028192983008921146f, 0.003386990400031209f, 0.0028336343821138144f, 0.002252696081995964f, 0.0028327158652246f, 0.0025010183453559875f, 0.002648153342306614f, 0.002976397518068552f, 0.0019520887872204185f, 0.0034223520196974277f, 0.003838399425148964f, 0.002489260397851467f);
static const ai_layer_format_type conv2d_80_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_82_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_82_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_82_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_82_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_82_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_82_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_82_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_82_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_82_t_in_0_fmt_scale_const_f32 = 0.08136273920536041f;
static const ai_float conv2d_82_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_82_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.00111971830483526f, 0.0021091520320624113f, 0.0006177127361297607f, 0.0014946378068998456f, 0.0012724347179755569f, 0.0008555566892027855f, 0.0014858664944767952f, 0.0019151895539835095f, 0.002285852562636137f, 0.001460657687857747f, 0.003142373636364937f, 0.0025316968094557524f, 0.001686186296865344f, 0.0014355285093188286f, 0.0014490255853161216f, 0.0008057531085796654f, 0.0018147998489439487f, 0.00221991422586143f, 0.0026718892622739077f, 0.001474499935284257f, 0.002105425111949444f, 0.001125117763876915f, 0.000975179485976696f, 0.0007836645236238837f, 0.0015085504855960608f, 0.0018553376430645585f, 0.002130972919985652f, 0.0008005221025086939f, 0.0023181180004030466f, 0.0004137862706556916f, 0.0007474248413927853f, 0.0009520153398625553f, 0.0015570709947496653f, 0.002956972923129797f, 0.0011962683638557792f, 0.0008489613537676632f, 0.0023689421359449625f, 0.0008831617888063192f, 0.0013453761348500848f, 0.001345686730928719f, 0.0010491074062883854f, 0.0009436236578039825f, 0.0003986348456237465f, 0.0024635260924696922f, 0.0013483793009072542f, 0.001436291728168726f, 0.0007597809308208525f, 0.0026388862170279026f, 0.0021930625662207603f, 0.0014646714553236961f, 0.00168509385548532f, 0.002413073554635048f, 0.0009601409547030926f, 0.001649287878535688f, 0.0021730430889874697f, 0.0011382992379367352f, 0.0005886234575882554f, 0.000810936326161027f, 0.0030211845878511667f, 0.0015997651498764753f, 0.001452344935387373f, 0.0009308108128607273f, 0.0004876856692135334f, 0.0017554281512275338f);
static const ai_layer_format_type conv2d_82_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_83_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_83_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_83_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_83_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_83_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_83_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_83_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_83_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_83_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_83_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_83_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_83_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_83_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.019001850858330727f, 0.0043668122962117195f, 0.013789256103336811f, 0.007213692180812359f, 0.021111484616994858f, 0.01904975064098835f, 0.010438976809382439f, 0.0051522026769816875f, 0.0037580630742013454f, 0.009484044276177883f, 0.004409265238791704f, 0.0055076987482607365f, 0.006385545711964369f, 0.006286578252911568f, 0.007981737144291401f, 0.01136412750929594f, 0.0049459743313491344f, 0.00581025518476963f, 0.006976662669330835f, 0.009844823740422726f, 0.0063067288137972355f, 0.011377743445336819f, 0.012108373455703259f, 0.01339171826839447f, 0.007029082626104355f, 0.003425993723794818f, 0.011585148051381111f, 0.007468159776180983f, 0.005189476069062948f, 0.010091493837535381f, 0.019512027502059937f, 0.012355629354715347f, 0.00806125532835722f, 0.003528978442773223f, 0.006958791986107826f, 0.006942413281649351f, 0.004744231700897217f, 0.013975461944937706f, 0.01109677366912365f, 0.005535747390240431f, 0.009297980926930904f, 0.013146504759788513f, 0.029801761731505394f, 0.0030750646255910397f, 0.018681183457374573f, 0.008993259631097317f, 0.005894212052226067f, 0.005210806615650654f, 0.00719760125502944f, 0.005203985143452883f, 0.007868809625506401f, 0.003561557736247778f, 0.013507182709872723f, 0.008246803656220436f, 0.011042173020541668f, 0.008426781743764877f, 0.013546186499297619f, 0.010682204738259315f, 0.0036006770096719265f, 0.007824956439435482f, 0.007525602821260691f, 0.015428108163177967f, 0.021985793486237526f, 0.005124812945723534f);
static const ai_u16 conv2d_83_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_83_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_84_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_84_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_84_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_84_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_84_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_84_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_84_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_84_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_84_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_84_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_84_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003211195347830653f, 0.004556992556899786f, 0.0030707204714417458f, 0.0031989223789423704f, 0.0035183709114789963f, 0.0039670723490417f, 0.0033184203784912825f, 0.0035423857625573874f, 0.0029683716129511595f, 0.003697466105222702f, 0.004681677091866732f, 0.0038407188840210438f, 0.0028924320358783007f, 0.0026973201893270016f, 0.0043989261612296104f, 0.0032573959324508905f, 0.003126074094325304f, 0.0017058567609637976f, 0.002616529818624258f, 0.004219590220600367f, 0.0030805852729827166f, 0.002979377517476678f, 0.002817048691213131f, 0.004415676463395357f, 0.0035597181413322687f, 0.0036648663226515055f, 0.002494155429303646f, 0.002316736616194248f, 0.004546613898128271f, 0.003017253940925002f, 0.00401723338291049f, 0.003061865922063589f, 0.004063833504915237f, 0.0037949972320348024f, 0.003246820066124201f, 0.003104971256107092f, 0.0023876407649368048f, 0.003235838608816266f, 0.002619996201246977f, 0.00288740498945117f, 0.0023885234259068966f, 0.0038316024001687765f, 0.0034284559078514576f, 0.0036506345495581627f, 0.003856297815218568f, 0.003737196559086442f, 0.0034804288297891617f, 0.0029611203353852034f, 0.0029266655910760164f, 0.00293801655061543f, 0.0033645518124103546f, 0.003272143192589283f, 0.0035604669246822596f, 0.004925411194562912f, 0.0036213030107319355f, 0.0037820355501025915f, 0.002559865126386285f, 0.00257073063403368f, 0.0024665575474500656f, 0.0030905234161764383f, 0.0028837670106440783f, 0.0027626845985651016f, 0.0025294499937444925f, 0.0045652836561203f);
static const ai_layer_format_type conv2d_84_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_86_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_86_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_86_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_86_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_86_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_86_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_86_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_86_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_86_t_in_0_fmt_scale_const_f32 = 0.08637408912181854f;
static const ai_float conv2d_86_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_86_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.00167157466057688f, 0.0006497836438938975f, 0.0007553831674158573f, 0.0017860844964161515f, 0.0014056607615202665f, 0.0018093108665198088f, 0.0008268081001006067f, 0.0011605995241552591f, 0.0017203213647007942f, 0.0008023894624784589f, 0.000457821850432083f, 0.0007349948864430189f, 0.0014267938677221537f, 0.0019329959759488702f, 0.0011863111285492778f, 0.0018191016279160976f, 0.000797653803601861f, 0.0010801356984302402f, 0.0006677003693766892f, 0.0012713571777567267f, 0.0021524454932659864f, 0.001169287832453847f, 0.0009290900779888034f, 0.0012186458334326744f, 0.0010795104317367077f, 0.0012440297286957502f, 0.0015221359208226204f, 0.001525601022876799f, 0.0006554741412401199f, 0.000646892178338021f, 0.000701802026014775f, 0.0016848010709509254f, 0.0018672890728339553f, 0.0009597470634616911f, 0.0006248822319321334f, 0.0011029083980247378f, 0.0013850339455530047f, 0.0014421161031350493f, 0.002599855652078986f, 0.0015778986271470785f, 0.001434955163858831f, 0.0007298309938050807f, 0.0007967713754624128f, 0.0011273904237896204f, 0.0014597000554203987f, 0.0012598877074196935f, 0.0017010676674544811f, 0.0006386925815604627f, 0.0016730570932850242f, 0.001191586023196578f, 0.0014410984003916383f, 0.001550645800307393f, 0.001516028423793614f, 0.0004917462356388569f, 0.0013233160134404898f, 0.0016385356429964304f, 0.0019440556643530726f, 0.0020261905156075954f, 0.002226955024525523f, 0.0014484220882877707f, 0.0018101786263287067f, 0.002177004935219884f, 0.0012227225815877318f, 0.0014047049917280674f);
static const ai_layer_format_type conv2d_86_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_87_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_87_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_87_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_87_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_87_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_87_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_87_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_87_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_87_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_87_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_87_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_87_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_87_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005830520298331976f, 0.01701570302248001f, 0.010229125618934631f, 0.006813631393015385f, 0.006058461964130402f, 0.0041188583709299564f, 0.007384597323834896f, 0.008163870312273502f, 0.008854731917381287f, 0.00899171270430088f, 0.018946433439850807f, 0.01507519744336605f, 0.007363821845501661f, 0.005025570280849934f, 0.015511419624090195f, 0.012500313110649586f, 0.007732706610113382f, 0.010644438676536083f, 0.0054230778478085995f, 0.009847481735050678f, 0.004219920374453068f, 0.008565983735024929f, 0.018630750477313995f, 0.009817629121243954f, 0.012205107137560844f, 0.01168331503868103f, 0.01101586502045393f, 0.007995350286364555f, 0.013444982469081879f, 0.010301565751433372f, 0.010768248699605465f, 0.006664698012173176f, 0.0047025252133607864f, 0.008762694895267487f, 0.015720168128609657f, 0.0073237731121480465f, 0.010626710020005703f, 0.006287482567131519f, 0.005136857740581036f, 0.009235609322786331f, 0.00512124365195632f, 0.023866133764386177f, 0.005868006031960249f, 0.007226800546050072f, 0.008259895257651806f, 0.007393213454633951f, 0.004927374422550201f, 0.010018197819590569f, 0.009975393302738667f, 0.006587259937077761f, 0.005662663374096155f, 0.007933950051665306f, 0.01169705018401146f, 0.023026589304208755f, 0.007248656824231148f, 0.006820628885179758f, 0.009775244630873203f, 0.004248864017426968f, 0.003688405966386199f, 0.011618287302553654f, 0.0052442098967731f, 0.0048938533291220665f, 0.005289677996188402f, 0.004294564947485924f);
static const ai_u16 conv2d_87_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_87_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_88_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_88_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_88_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_88_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_88_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_88_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_88_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_88_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_88_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_88_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_88_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002530355704948306f, 0.0035502526443451643f, 0.0030991737730801105f, 0.0028700721450150013f, 0.0037585576064884663f, 0.002855373779311776f, 0.0028840675950050354f, 0.004673113580793142f, 0.003114597871899605f, 0.0028501024935394526f, 0.0036601682659238577f, 0.003099157242104411f, 0.0040792315267026424f, 0.004821219947189093f, 0.003648148151114583f, 0.0035997324157506227f, 0.004570897668600082f, 0.0036880166735500097f, 0.003787796013057232f, 0.00313477567397058f, 0.003394382307305932f, 0.003365729469805956f, 0.003067260142415762f, 0.0033526066690683365f, 0.005277539137750864f, 0.002430662978440523f, 0.005030219908803701f, 0.004580235108733177f, 0.0025131760630756617f, 0.00274412939324975f, 0.0035582364071160555f, 0.0039044374134391546f, 0.003412343794479966f, 0.0035701552405953407f, 0.003126387717202306f, 0.0043393527157604694f, 0.0031454022973775864f, 0.005393801722675562f, 0.004383844323456287f, 0.004713979549705982f, 0.0032086288556456566f, 0.0024827723391354084f, 0.004352640360593796f, 0.003859046148136258f, 0.003816489363089204f, 0.005447414703667164f, 0.004687730688601732f, 0.003851631423458457f, 0.0034137461334466934f, 0.004260338842868805f, 0.004668375011533499f, 0.0038528989534825087f, 0.004014073871076107f, 0.0037783498410135508f, 0.003916648216545582f, 0.004384284373372793f, 0.003127951407805085f, 0.003242486622184515f, 0.0032718598376959562f, 0.002725487807765603f, 0.003921952564269304f, 0.0032184068113565445f, 0.0027707903645932674f, 0.003501073457300663f);
static const ai_layer_format_type conv2d_88_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_90_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_90_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_90_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_90_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_90_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_90_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_90_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_90_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_90_t_in_0_fmt_scale_const_f32 = 0.08637408912181854f;
static const ai_float conv2d_90_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_90_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0008669196395203471f, 0.0018260382348671556f, 0.0005919719114899635f, 0.001414951402693987f, 0.001077529159374535f, 0.0015774567145854235f, 0.0023139489348977804f, 0.00240170955657959f, 0.000979255186393857f, 0.0018893092637881637f, 0.0018021892756223679f, 0.0012828876497223973f, 0.002397798467427492f, 0.0013411521213129163f, 0.0005603664903901517f, 0.001024295692332089f, 0.001366881188005209f, 0.0013634625356644392f, 0.0011577736586332321f, 0.0014585779281333089f, 0.0018792568007484078f, 0.0006921832682564855f, 0.0021538303699344397f, 0.0012123127235099673f, 0.0004475992755033076f, 0.0005384013056755066f, 0.00177055096719414f, 0.001442638342268765f, 0.0007125188712961972f, 0.0011548699112609029f, 0.0014522974379360676f, 0.000574445934034884f, 0.001484719105064869f, 0.0005609983345493674f, 0.0016602404648438096f, 0.0004973442410118878f, 0.0017180334543809295f, 0.0012304207775741816f, 0.0010771040106192231f, 0.0010971622541546822f, 0.0017034370684996247f, 0.0013924977974966168f, 0.0008634896948933601f, 0.0012495039263740182f, 0.0021252210717648268f, 0.001140638254582882f, 0.000658820616081357f, 0.0010172108886763453f, 0.0007041484350338578f, 0.0008146602194756269f, 0.0014444689732044935f, 0.0009078868897631764f, 0.0009632647270336747f, 0.0018367181764915586f, 0.0009604360093362629f, 0.0004216461384203285f, 0.001212549745105207f, 0.0006113903364166617f, 0.000577577855437994f, 0.0010844272328540683f, 0.0011026147985830903f, 0.0026822122745215893f, 0.002089673187583685f, 0.000799161905888468f);
static const ai_layer_format_type conv2d_90_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_91_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_91_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_91_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_91_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_91_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_91_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_91_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_91_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_91_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_91_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_91_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_91_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_91_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.01263488456606865f, 0.007490392308682203f, 0.01932692900300026f, 0.005104445852339268f, 0.007254583295434713f, 0.008093263022601604f, 0.003762367879971862f, 0.005904428195208311f, 0.015473736450076103f, 0.005142081994563341f, 0.006713600363582373f, 0.00856879260390997f, 0.004336503800004721f, 0.009668944403529167f, 0.011059381999075413f, 0.00965194683521986f, 0.0061117964796721935f, 0.004958944860845804f, 0.011344799771904945f, 0.00439210282638669f, 0.011621398851275444f, 0.014075074344873428f, 0.003603391582146287f, 0.011017671786248684f, 0.011698988266289234f, 0.006597799248993397f, 0.00502006383612752f, 0.0054276976734399796f, 0.016788888722658157f, 0.01989872008562088f, 0.005340995732694864f, 0.011624589562416077f, 0.0071185072883963585f, 0.013698302209377289f, 0.006906322669237852f, 0.012589972466230392f, 0.010823363438248634f, 0.005668637342751026f, 0.007009499706327915f, 0.004915718454867601f, 0.0069236415438354015f, 0.005702922120690346f, 0.019664587453007698f, 0.011963550001382828f, 0.005906164646148682f, 0.0067628053948283195f, 0.012753737159073353f, 0.008107652887701988f, 0.0193933192640543f, 0.00800637248903513f, 0.009346292354166508f, 0.014416392892599106f, 0.006916539743542671f, 0.004908545408397913f, 0.007541292812675238f, 0.01125482190400362f, 0.006035341415554285f, 0.007509137503802776f, 0.015583096072077751f, 0.00783537421375513f, 0.007728221360594034f, 0.005382828880101442f, 0.006272397004067898f, 0.00829375721514225f);
static const ai_u16 conv2d_91_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_91_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_92_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_92_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_92_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_92_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_92_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_92_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_92_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_92_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_92_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_92_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_92_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004752255044877529f, 0.003325873054563999f, 0.004349849186837673f, 0.004034892190247774f, 0.005616359878331423f, 0.005115164909511805f, 0.004513978026807308f, 0.004150653723627329f, 0.004504974465817213f, 0.00433445954695344f, 0.004006561357527971f, 0.002980290213599801f, 0.005773755256086588f, 0.005805425811558962f, 0.003909063991159201f, 0.0038133994676172733f, 0.0033457267563790083f, 0.0038085714913904667f, 0.004370856564491987f, 0.009902073070406914f, 0.004263733513653278f, 0.004754714202135801f, 0.0044339243322610855f, 0.00400781212374568f, 0.003598302835598588f, 0.004002541769295931f, 0.005033545196056366f, 0.006505308207124472f, 0.0033175451681017876f, 0.004261787515133619f, 0.004470606334507465f, 0.00445465836673975f, 0.003990327473729849f, 0.0033118417486548424f, 0.003679481567814946f, 0.00412107864394784f, 0.003485526889562607f, 0.005662641488015652f, 0.00342767545953393f, 0.003335237503051758f, 0.004636515863239765f, 0.004509869962930679f, 0.00481505086645484f, 0.004392026923596859f, 0.002371734706684947f, 0.00465990137308836f, 0.003797377459704876f, 0.003107791766524315f, 0.004848829470574856f, 0.005794491618871689f, 0.005710780620574951f, 0.004089751280844212f, 0.0036286339163780212f, 0.004476307891309261f, 0.00466583389788866f, 0.0068192011676728725f, 0.0033504620660096407f, 0.003526870859786868f, 0.004354625474661589f, 0.00455440254881978f, 0.004306045826524496f, 0.004766558296978474f, 0.0030768774449825287f, 0.003587601473554969f);
static const ai_layer_format_type conv2d_92_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_94_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_94_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_94_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_94_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_94_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_94_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_94_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_94_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_94_t_in_0_fmt_scale_const_f32 = 0.08995189517736435f;
static const ai_float conv2d_94_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_94_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.001216926728375256f, 0.00100974109955132f, 0.0005702790804207325f, 0.0016163744730874896f, 0.0009364273282699287f, 0.0004611070908140391f, 0.0009452977101318538f, 0.0010997102363035083f, 0.001666660769842565f, 0.0012381360866129398f, 0.0010748094646260142f, 0.0010918386979028583f, 0.0005246345535852015f, 0.0006692889146506786f, 0.0012405406450852752f, 0.0008577574626542628f, 0.0006572440615855157f, 0.0012303754920139909f, 0.0007556984783150256f, 0.0006879763677716255f, 0.0012576066656038165f, 0.0007477092440240085f, 0.0006020875880494714f, 0.0008350296411663294f, 0.0005972364451736212f, 0.0007506993133574724f, 0.0009488523937761784f, 0.0009364971774630249f, 0.00047362438635900617f, 0.002863186178728938f, 0.0012179022887721658f, 0.0007807668298482895f, 0.0005144150927662849f, 0.0010731196962296963f, 0.000798500026576221f, 0.000855796504765749f, 0.0012470341753214598f, 0.0005248668021522462f, 0.0007889550179243088f, 0.002006358467042446f, 0.002317470731213689f, 0.00047743829782120883f, 0.0005380689981393516f, 0.0009720892994664609f, 0.0005606653867289424f, 0.0008872243924997747f, 0.0013490172568708658f, 0.0011042776750400662f, 0.0010351913515478373f, 0.001562371850013733f, 0.001389677170664072f, 0.0004347182111814618f, 0.0010223414283245802f, 0.0007184426067396998f, 0.00042670650873333216f, 0.0016216051299124956f, 0.0004728796484414488f, 0.0009586738306097686f, 0.0014680707827210426f, 0.0012471851659938693f, 0.0005926461308263242f, 0.0011524606961756945f, 0.0009872178779914975f, 0.0007152673206292093f);
static const ai_layer_format_type conv2d_94_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_95_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_95_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_95_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_95_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_95_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_95_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_95_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_95_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_95_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_95_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_95_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_95_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_95_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.00646567065268755f, 0.008413872681558132f, 0.009635737165808678f, 0.004952097311615944f, 0.01243607234209776f, 0.011868495494127274f, 0.009679312817752361f, 0.009504986926913261f, 0.005094744730740786f, 0.009539147838950157f, 0.009539688006043434f, 0.004366675391793251f, 0.010840212926268578f, 0.006689262110739946f, 0.0072232745587825775f, 0.008464090526103973f, 0.006510858424007893f, 0.006380454637110233f, 0.010616929270327091f, 0.012920367531478405f, 0.005811435170471668f, 0.007757772691547871f, 0.012710669077932835f, 0.011970185674726963f, 0.013473679311573505f, 0.007600769400596619f, 0.010118814185261726f, 0.009390260092914104f, 0.007669626269489527f, 0.004870763048529625f, 0.005114112049341202f, 0.012063950300216675f, 0.02736533433198929f, 0.01234615221619606f, 0.013375578448176384f, 0.019270779564976692f, 0.004618204664438963f, 0.011272058822214603f, 0.012410619296133518f, 0.0035688576754182577f, 0.005989976692944765f, 0.03111034817993641f, 0.008568516932427883f, 0.005893793422728777f, 0.006941930390894413f, 0.005249385721981525f, 0.004246387165039778f, 0.011078712530434132f, 0.005205831490457058f, 0.004855602513998747f, 0.010548374615609646f, 0.021057603880763054f, 0.00717795779928565f, 0.004297662526369095f, 0.012130404822528362f, 0.004102576524019241f, 0.019257724285125732f, 0.00730337155982852f, 0.00670744339004159f, 0.006734910421073437f, 0.011472268961369991f, 0.005488864146173f, 0.004626830108463764f, 0.011260570026934147f);
static const ai_u16 conv2d_95_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_95_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_96_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_96_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_96_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_96_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_96_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_96_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_96_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_96_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_96_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_96_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_96_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0065911696292459965f, 0.004902517888695002f, 0.004708979278802872f, 0.005904436111450195f, 0.007587116211652756f, 0.004073104355484247f, 0.004852338694036007f, 0.0046194931492209435f, 0.0048241326585412025f, 0.006151833105832338f, 0.006304049398750067f, 0.004401954356580973f, 0.006242253351956606f, 0.006934209726750851f, 0.00544477766379714f, 0.004181991331279278f, 0.0055163828656077385f, 0.005860397592186928f, 0.005128968041390181f, 0.005798009689897299f, 0.005581206176429987f, 0.0053624240681529045f, 0.005826292093843222f, 0.005168206058442593f, 0.004640384577214718f, 0.004679101053625345f, 0.0049059707671403885f, 0.005844845902174711f, 0.007176605518907309f, 0.0064860922284424305f, 0.006012728903442621f, 0.005308776628226042f, 0.004465015605092049f, 0.006894860882312059f, 0.00471779378131032f, 0.006219443399459124f, 0.0047414349392056465f, 0.006211584433913231f, 0.004713655915111303f, 0.004140300210565329f, 0.004425839055329561f, 0.006355816498398781f, 0.005947167053818703f, 0.003963754512369633f, 0.005043878685683012f, 0.005563357844948769f, 0.0052911825478076935f, 0.005269293207675219f, 0.004818688612431288f, 0.008024031296372414f, 0.005817171651870012f, 0.0045079756528139114f, 0.005443167872726917f, 0.003921205177903175f, 0.006096193101257086f, 0.005046050529927015f, 0.007315823342651129f, 0.007299049757421017f, 0.00474803801625967f, 0.004870837554335594f, 0.004018179140985012f, 0.005312217865139246f, 0.0041017066687345505f, 0.005063596647232771f);
static const ai_layer_format_type conv2d_96_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_98_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_98_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_98_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_98_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_98_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_98_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_98_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_98_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_98_t_in_0_fmt_scale_const_f32 = 0.11131168156862259f;
static const ai_float conv2d_98_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_98_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0010259748669341207f, 0.00046003906754776835f, 0.0004250862402841449f, 0.00031682447297498584f, 0.0006069259252399206f, 0.0006704225670546293f, 0.0004001641646027565f, 0.0005882913828827441f, 0.00043502377229742706f, 0.0008675016579218209f, 0.0004184281569905579f, 0.0005242862971499562f, 0.0009019681019708514f, 0.00043582540820352733f, 0.0008188820211216807f, 0.001313557499088347f, 0.0012799353571608663f, 0.0005328253610059619f, 0.0013109324499964714f, 0.0009314437629655004f, 0.0012704400578513741f, 0.0003598557668738067f, 0.0008557201363146305f, 0.0012090139789506793f, 0.0015882655279710889f, 0.000694712100084871f, 0.0005328023689799011f, 0.0012082790490239859f, 0.0008580546709708869f, 0.0013001268962398171f, 0.0006984532810747623f, 0.001153149758465588f, 0.000889525399543345f, 0.0013074149610474706f, 0.0007394133135676384f, 0.0007121795788407326f, 0.0012756832875311375f, 0.0015669668791815639f, 0.001144800684414804f, 0.0011929585598409176f, 0.0005067791789770126f, 0.0008666327921673656f, 0.001937568886205554f, 0.000375590956537053f, 0.0008580610156059265f, 0.0005058702663518488f, 0.0003993854916188866f, 0.0011321405181661248f, 0.0009511752286925912f, 0.00043763421126641333f, 0.0005741760251112282f, 0.0010707530891522765f, 0.0006691768649034202f, 0.0004963397514075041f, 0.00043509999522939324f, 0.0015786145813763142f, 0.0010083982488140464f, 0.0006380181293934584f, 0.0008822091040201485f, 0.0010533995227888227f, 0.0015600565820932388f, 0.0008357689366675913f, 0.0006375786615535617f, 0.00078559824032709f);
static const ai_layer_format_type conv2d_98_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_99_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_99_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_99_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_99_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_99_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_99_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_99_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_99_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_99_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_99_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_99_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_99_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_99_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0070157176814973354f, 0.010214162059128284f, 0.009007628075778484f, 0.021657904610037804f, 0.00606408528983593f, 0.01360369473695755f, 0.010900297202169895f, 0.005577023606747389f, 0.013488182798027992f, 0.0059846872463822365f, 0.012994125485420227f, 0.010527439415454865f, 0.004821496084332466f, 0.01371745765209198f, 0.008035851642489433f, 0.0046760207042098045f, 0.005889590829610825f, 0.012130037881433964f, 0.005202961154282093f, 0.00974363461136818f, 0.007323346100747585f, 0.015098429284989834f, 0.012047890573740005f, 0.0059482683427631855f, 0.0057383752427995205f, 0.009524419903755188f, 0.010706529952585697f, 0.0039915842935442924f, 0.012362927198410034f, 0.005287171341478825f, 0.011951233260333538f, 0.006235911976546049f, 0.0063270702958106995f, 0.007527812384068966f, 0.011551077477633953f, 0.0085025979205966f, 0.006310462020337582f, 0.0039045941084623337f, 0.007284350693225861f, 0.01233634538948536f, 0.011915990151464939f, 0.009365198202431202f, 0.010617551393806934f, 0.009493407793343067f, 0.008290239609777927f, 0.011284413747489452f, 0.01094278134405613f, 0.009594901464879513f, 0.003978291992098093f, 0.013468374498188496f, 0.012735716998577118f, 0.005272482056170702f, 0.009809797629714012f, 0.009894929826259613f, 0.027237163856625557f, 0.0037291471380740404f, 0.00359839154407382f, 0.008422212675213814f, 0.005545593798160553f, 0.005745512433350086f, 0.005498598329722881f, 0.00848437286913395f, 0.005095367319881916f, 0.007031846325844526f);
static const ai_u16 conv2d_99_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_99_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_100_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_100_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_100_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_100_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_100_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_100_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_100_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_100_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_100_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_100_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_100_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.006229854188859463f, 0.006480736192315817f, 0.003189828945323825f, 0.009581184946000576f, 0.004846062045544386f, 0.005572952795773745f, 0.005345648620277643f, 0.004747568164020777f, 0.0070737749338150024f, 0.008355066180229187f, 0.0060125114396214485f, 0.008841815404593945f, 0.00555868586525321f, 0.008681736886501312f, 0.007204219698905945f, 0.005547514650970697f, 0.006286626681685448f, 0.007172031328082085f, 0.009087375365197659f, 0.007528182119131088f, 0.006119784899055958f, 0.00790472887456417f, 0.004309389274567366f, 0.005629999563097954f, 0.007375986780971289f, 0.004323504399508238f, 0.005209688562899828f, 0.009063243865966797f, 0.006891694385558367f, 0.006031259428709745f, 0.006629649084061384f, 0.004856823477894068f, 0.0074045476503670216f, 0.0062138112261891365f, 0.007599141914397478f, 0.006604035850614309f, 0.004660405684262514f, 0.007513876538723707f, 0.007830552756786346f, 0.005047911312431097f, 0.007294130511581898f, 0.006793491076678038f, 0.0036536843981593847f, 0.0061805034056305885f, 0.005486784037202597f, 0.005176580511033535f, 0.006060502491891384f, 0.005584007129073143f, 0.006892020348459482f, 0.006781968288123608f, 0.0059381648898124695f, 0.009587577544152737f, 0.00772895896807313f, 0.005963526666164398f, 0.00656631775200367f, 0.007515709847211838f, 0.006522043142467737f, 0.007911155000329018f, 0.006097610108554363f, 0.005622202530503273f, 0.005759575869888067f, 0.009506001137197018f, 0.005514058284461498f, 0.0058990586549043655f);
static const ai_layer_format_type conv2d_100_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;



static const ai_u16 conv2d_104_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_104_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_104_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_104_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_104_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_104_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_104_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_104_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_104_t_in_0_fmt_scale_const_f32 = 0.1252027153968811f;
static const ai_float conv2d_104_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_104_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0006503199110738933f, 0.00045058736577630043f, 0.0006732398178428411f, 0.0019580379594117403f, 0.0005563009763136506f, 0.0007947295089252293f, 0.00025942534557543695f, 0.0004706911277025938f, 0.0014458009973168373f, 0.0006874383543618023f, 0.000316188030410558f, 0.000206180484383367f, 0.0002641793107613921f, 0.0005701228510588408f, 0.0007180761313065886f, 0.0006513208500109613f, 0.0006206908146850765f, 0.0006297143409028649f, 0.0012514410773292184f, 0.0010058850748464465f, 0.0004973359755240381f, 0.0005473454366438091f, 0.0010070083662867546f, 0.0007638884708285332f, 0.0003716731444001198f, 0.0008293454302474856f, 0.0006973260315135121f, 0.001125724520534277f, 0.0005216143908910453f, 0.00023091718321666121f, 0.00037343305302783847f, 0.0007584544946439564f, 0.0009720287634991109f, 0.0004671426140703261f, 0.000717399874702096f, 0.0006129726534709334f, 0.000910750706680119f, 0.0003389536286704242f, 0.0008961273124441504f, 0.0009550013928674161f, 0.0011554834200069308f, 0.0006387081230059266f, 0.0004557011416181922f, 0.0009355359943583608f, 0.0004830553662031889f, 0.00096870370907709f, 0.0005427623982541263f, 0.0007425110088661313f, 0.0003400345449335873f, 0.0007132295868359506f, 0.0009090479579754174f, 0.0011216431157663465f, 0.0007176444632932544f, 0.00031591372680850327f, 0.00014237826690077782f, 0.0005090344930067658f, 0.0005341353244148195f, 0.000802862923592329f, 0.0007731688092462718f, 0.00036111631197854877f, 0.00016164917906280607f, 0.0005751496064476669f, 0.0007444306393153965f, 0.00047386199003085494f, 0.00038200136623345315f, 0.0004959875368513167f, 0.0005993408849462867f, 0.0005717463209293783f, 0.0005892095505259931f, 0.000920378603041172f, 0.0005677739973179996f, 0.0005296837189234793f, 0.001398036489263177f, 0.0009586611995473504f, 0.0004784493357874453f, 0.0009127433877438307f, 0.0010855360887944698f, 0.00026527364389039576f, 0.0006073805270716548f, 0.0003531057445798069f, 0.0004758413415402174f, 0.0004264629678800702f, 0.0005977818509563804f, 0.0006793219363316894f, 0.0004742230521515012f, 0.0018884703749790788f, 0.00027464667800813913f, 0.000639370467979461f, 0.0010605024872347713f, 0.0008842506213113666f, 0.0003959610767196864f, 0.0002180642622988671f, 0.0006214587483555079f, 0.00041197059908881783f, 0.0003865292528644204f, 0.00035919834044761956f, 0.0003856286348309368f, 0.00036099919816479087f, 0.0012167443055659533f, 0.0009999517351388931f, 0.0009212918230332434f, 0.0009334060014225543f, 0.0009299393277615309f, 0.0005828049615956843f, 0.0010915276361629367f, 0.0004862373461946845f, 0.0005493803764693439f, 0.0005549443303607404f, 0.000503098766785115f, 0.0008231576648540795f, 0.0009148440440185368f, 0.001294460496865213f, 0.001135733793489635f, 0.0005276537849567831f, 0.0005139092681929469f, 0.0006848332122899592f, 0.0005782605148851871f, 0.0007788895163685083f, 0.0006246514967642725f, 0.0010130491573363543f, 0.0005852088797837496f, 9.86154773272574e-05f, 0.00026557737146504223f, 0.0009422521688975394f, 0.00014338226174004376f, 0.0005045196157880127f, 0.00047025392996147275f, 0.0005335097084753215f);
static const ai_layer_format_type conv2d_104_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_105_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_105_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_105_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_105_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_105_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_105_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_105_l_stride_1_const_u16 = 2;
static const ai_u16 conv2d_105_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_105_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_105_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_105_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_105_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_105_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003841338912025094f, 0.0035575886722654104f, 0.0058550457470119f, 0.0014752561692148447f, 0.0034529229160398245f, 0.0028624983970075846f, 0.007838087156414986f, 0.005296748131513596f, 0.0028792587108910084f, 0.00290836114436388f, 0.01015176810324192f, 0.012659218162298203f, 0.007889893837273121f, 0.004588896408677101f, 0.003236846998333931f, 0.002605832414701581f, 0.002586276503279805f, 0.0067241317592561245f, 0.0060548861511051655f, 0.002057927194982767f, 0.005690502934157848f, 0.0038162358105182648f, 0.002495563356205821f, 0.002816256135702133f, 0.005292383022606373f, 0.004435064736753702f, 0.003403661074116826f, 0.0022750413045287132f, 0.0036938802804797888f, 0.011066504754126072f, 0.006245168391615152f, 0.0018689982825890183f, 0.003445537993684411f, 0.010052521713078022f, 0.003020394593477249f, 0.003143211593851447f, 0.002041266532614827f, 0.007804755121469498f, 0.0022691283375024796f, 0.0048475987277925014f, 0.0020535460207611322f, 0.003247019136324525f, 0.0038509969599545f, 0.0032421473879367113f, 0.005863613914698362f, 0.0028751385398209095f, 0.004243720322847366f, 0.0029548790771514177f, 0.010823254473507404f, 0.0032044213730841875f, 0.003499107202515006f, 0.004758656490594149f, 0.0044220020063221455f, 0.007963091135025024f, 0.013005401007831097f, 0.0032597114332020283f, 0.00448868703097105f, 0.003210660768672824f, 0.002836408093571663f, 0.00842142291367054f, 0.008696203120052814f, 0.004342147149145603f, 0.0036978707648813725f, 0.003604249795898795f, 0.004717643838375807f, 0.0036325734108686447f, 0.003340417519211769f, 0.004456464201211929f, 0.002618404570966959f, 0.0037630070000886917f, 0.0028228037990629673f, 0.004247183445841074f, 0.002618128899484873f, 0.002697873394936323f, 0.004472089931368828f, 0.003877018578350544f, 0.002712121233344078f, 0.0065148877911269665f, 0.004025618080049753f, 0.005284983664751053f, 0.007487122435122728f, 0.006390271242707968f, 0.003525931155309081f, 0.002095878589898348f, 0.005716138053685427f, 0.002347396919503808f, 0.006851918995380402f, 0.004701109137386084f, 0.002274447586387396f, 0.003109739860519767f, 0.00943574495613575f, 0.014235504902899265f, 0.003282171441242099f, 0.0034809596836566925f, 0.0046725282445549965f, 0.004943691194057465f, 0.005235062912106514f, 0.00811315793544054f, 0.002587646245956421f, 0.007774519734084606f, 0.0022422424517571926f, 0.002332781907171011f, 0.002964562503620982f, 0.004635146353393793f, 0.002572019584476948f, 0.005046081729233265f, 0.0037308521568775177f, 0.00514567643404007f, 0.005976776592433453f, 0.002628826769068837f, 0.004428924061357975f, 0.002156949369236827f, 0.00201961537823081f, 0.007606264669448137f, 0.002879073843359947f, 0.0022121549118310213f, 0.0053048632107675076f, 0.0027611630503088236f, 0.005864548496901989f, 0.0023830190766602755f, 0.003062962554395199f, 0.011290328577160835f, 0.009697643108665943f, 0.0034165773540735245f, 0.017432840541005135f, 0.00325237144716084f, 0.0031579886563122272f, 0.005660053808242083f);
static const ai_u16 conv2d_105_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_105_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_106_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_106_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_106_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_106_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_106_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_106_t_out_0_shape_ch_const_u16 = 256;
static const ai_i8 conv2d_106_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_106_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_106_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_106_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_106_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002032221993431449f, 0.0020880524534732103f, 0.0025246243458241224f, 0.002864894224330783f, 0.002584934700280428f, 0.0027376438956707716f, 0.0021680183708667755f, 0.0026774730067700148f, 0.0028805574402213097f, 0.0024384912103414536f, 0.003424067283049226f, 0.002082381397485733f, 0.0034567497204989195f, 0.001889414037577808f, 0.0029802843928337097f, 0.0024329719599336386f, 0.003381632501259446f, 0.001874103443697095f, 0.0017759875627234578f, 0.0023133864160627127f, 0.0025368642527610064f, 0.002900051884353161f, 0.002420608652755618f, 0.0027862805873155594f, 0.0029178087133914232f, 0.001760912244208157f, 0.0013802525354549289f, 0.003165916074067354f, 0.002287914277985692f, 0.0019644631538540125f, 0.0017745989607647061f, 0.0030379469972103834f, 0.003069589613005519f, 0.0026142459828406572f, 0.002118196338415146f, 0.001691616722382605f, 0.002915345598012209f, 0.0028576022014021873f, 0.002845002571120858f, 0.002422530669718981f, 0.002115699928253889f, 0.002272622659802437f, 0.0022601643577218056f, 0.0030781314708292484f, 0.0029704784974455833f, 0.0023357567843049765f, 0.002818188862875104f, 0.0025774287059903145f, 0.0026064214762300253f, 0.0017545766895636916f, 0.0022395127452909946f, 0.0024489571806043386f, 0.002268347190693021f, 0.0020084413699805737f, 0.0018932139500975609f, 0.0038360655307769775f, 0.0029873971361666918f, 0.0022232532501220703f, 0.0027719461359083652f, 0.0014705249341204762f, 0.0018467468908056617f, 0.002339517930522561f, 0.0019867634400725365f, 0.002865741727873683f, 0.0034176514018326998f, 0.0021824673749506474f, 0.0014919039094820619f, 0.0025627908762544394f, 0.0022035310976207256f, 0.0025001815520226955f, 0.0023752639535814524f, 0.0015684501267969608f, 0.0017466229619458318f, 0.004519511014223099f, 0.002403171267360449f, 0.002256920328363776f, 0.002811236074194312f, 0.0025876767467707396f, 0.002349195536226034f, 0.002632732503116131f, 0.0033871550112962723f, 0.0023185666650533676f, 0.002591585973277688f, 0.0027198505122214556f, 0.002928023459389806f, 0.0020759988110512495f, 0.002560956636443734f, 0.00215847697108984f, 0.003007053630426526f, 0.0034696063958108425f, 0.0024479927960783243f, 0.003051870036870241f, 0.002118009375408292f, 0.0020639956928789616f, 0.004370506852865219f, 0.0021750798914581537f, 0.002648301888257265f, 0.0017724018543958664f, 0.004244973883032799f, 0.0030612957198172808f, 0.0018536050338298082f, 0.0021031456999480724f, 0.0023843080271035433f, 0.0022583268582820892f, 0.002118126256391406f, 0.0020475005730986595f, 0.0033025031443685293f, 0.001864810474216938f, 0.0024304112885147333f, 0.0023249017540365458f, 0.0019348806235939264f, 0.0018725196132436395f, 0.003527903463691473f, 0.0022458182647824287f, 0.0021753599867224693f, 0.0023783401120454073f, 0.0028791248332709074f, 0.0019295720849186182f, 0.002275547245517373f, 0.0032963885460048914f, 0.0024413152132183313f, 0.0028918504249304533f, 0.0023975232616066933f, 0.0027675230521708727f, 0.001975968247279525f, 0.0029219440184533596f, 0.002490314422175288f, 0.0023823610972613096f, 0.0026820919010788202f, 0.00392322288826108f, 0.002262848662212491f, 0.0017774436855688691f, 0.00260396976955235f, 0.00268659763969481f, 0.001965644070878625f, 0.0017246461939066648f, 0.002510516904294491f, 0.0022165493573993444f, 0.0019121597288176417f, 0.002256970154121518f, 0.0027005616575479507f, 0.0031196929048746824f, 0.0021581677719950676f, 0.0021575249265879393f, 0.003944613039493561f, 0.0025592546444386244f, 0.002757038688287139f, 0.0020461317617446184f, 0.002320844680070877f, 0.002383727114647627f, 0.002198759699240327f, 0.0033450566697865725f, 0.0021220019552856684f, 0.002813216531649232f, 0.002519661094993353f, 0.0021896769758313894f, 0.002216948661953211f, 0.0020121203269809484f, 0.0018549221567809582f, 0.0017057373188436031f, 0.0014572375221177936f, 0.0016811429522931576f, 0.002895718440413475f, 0.0020763699430972338f, 0.0023964750580489635f, 0.0036042449064552784f, 0.0013006114168092608f, 0.002359829843044281f, 0.003114580875262618f, 0.0031575397588312626f, 0.003046473255380988f, 0.002446402097120881f, 0.0020367945544421673f, 0.002658075885847211f, 0.004156921524554491f, 0.0018252101726830006f, 0.002757023088634014f, 0.0022660931572318077f, 0.002756234724074602f, 0.0038400667253881693f, 0.002706996165215969f, 0.002060971688479185f, 0.002132284687831998f, 0.0020912587642669678f, 0.002518243622034788f, 0.0026193552184849977f, 0.0027660594787448645f, 0.002226336160674691f, 0.0020917414221912622f, 0.0016682950081303716f, 0.0027299474459141493f, 0.002532804384827614f, 0.0021260487847030163f, 0.0021237290930002928f, 0.0028028280939906836f, 0.002275590319186449f, 0.002816644962877035f, 0.0024692111182957888f, 0.003029191866517067f, 0.002113333670422435f, 0.002307287650182843f, 0.0031356194522231817f, 0.0021937747951596975f, 0.00274843443185091f, 0.003491672920063138f, 0.0012893108651041985f, 0.002222991082817316f, 0.0026392070576548576f, 0.0034842141903936863f, 0.002690488938242197f, 0.002431572414934635f, 0.002028699731454253f, 0.0032432982698082924f, 0.001816499512642622f, 0.002369835041463375f, 0.003134748199954629f, 0.0021408002357929945f, 0.00290853064507246f, 0.002063462045043707f, 0.0017159708077087998f, 0.0021693301387131214f, 0.0023469736333936453f, 0.0019658610690385103f, 0.0024389319587498903f, 0.0034686243161559105f, 0.0023240798618644476f, 0.0028592776507139206f, 0.004874974023550749f, 0.0025248255115002394f, 0.0027042534202337265f, 0.0021992481779307127f, 0.001984042814001441f, 0.0020267569925636053f, 0.0018312496831640601f, 0.0020365493837743998f, 0.0029689655639231205f, 0.004642909858375788f, 0.0029894071631133556f, 0.002710175234824419f, 0.001807858468964696f, 0.00286560645326972f, 0.002286763396114111f, 0.00264991563744843f, 0.0010827684309333563f, 0.002534269355237484f, 0.0017248541116714478f, 0.0017463278491050005f, 0.002465511905029416f, 0.002268104813992977f, 0.0027208952233195305f, 0.0018930534133687615f, 0.0023680045269429684f, 0.003268045838922262f, 0.0020711959805339575f, 0.0019497296307235956f, 0.001683044945821166f);
static const ai_layer_format_type conv2d_106_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_107_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_107_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_107_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_107_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_107_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_107_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_107_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_107_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_107_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_107_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_107_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0010102195665240288f, 0.0014139778213575482f, 0.001720376661978662f, 0.0015073511749505997f, 0.0015156278386712074f, 0.0017687513027340174f, 0.0013907115207985044f, 0.0013665709411725402f, 0.0011151866056025028f, 0.001590222935192287f, 0.0013942642835900187f, 0.0014338480541482568f, 0.0011699129827320576f, 0.0015802084235474467f, 0.0010415221331641078f, 0.0015989078674465418f, 0.0011626840569078922f, 0.0013368490617722273f, 0.0015943220350891352f, 0.001836669514887035f, 0.0012781721306964755f, 0.0012875620741397142f, 0.001222307444550097f, 0.001264380756765604f, 0.001451799995265901f, 0.0017944839783012867f, 0.0017645451007410884f, 0.0016379219014197588f, 0.0013019501930102706f, 0.0015842810971662402f, 0.001470471965149045f, 0.0011738180182874203f, 0.0011630892986431718f, 0.0012530499370768666f, 0.0012634361628443003f, 0.0014970424817875028f, 0.00156084552872926f, 0.0012759577948600054f, 0.0016071493737399578f, 0.0012112425174564123f, 0.0015737515641376376f, 0.0021614597644656897f, 0.0015435481909662485f, 0.0010649198666214943f, 0.0012405304005369544f, 0.0017308850074186921f, 0.0014008929720148444f, 0.0011578584089875221f, 0.0015421747229993343f, 0.0011956191156059504f, 0.0013142843963578343f, 0.0008279616013169289f, 0.002227522199973464f, 0.0014703602064400911f, 0.0018595088040456176f, 0.0013974689645692706f, 0.001274513779208064f, 0.00120774214155972f, 0.0019224875140935183f, 0.0012281517265364528f, 0.0012011685175821185f, 0.0015434201341122389f, 0.001424102229066193f, 0.0014883647672832012f, 0.0014728335663676262f, 0.001623301999643445f, 0.0018213641596958041f, 0.0017666793428361416f, 0.001637670211493969f, 0.0013950441498309374f, 0.001869932166300714f, 0.001422913046553731f, 0.0012215262977406383f, 0.0013916520401835442f, 0.0012876663822680712f, 0.0014916099607944489f, 0.001608906197361648f, 0.001668892684392631f, 0.0012381229316815734f, 0.0011632725363597274f, 0.0018198915058746934f, 0.0017149588093161583f, 0.0013502074871212244f, 0.001363274990580976f, 0.0012989352690055966f, 0.0015584746142849326f, 0.0012535701971501112f, 0.0012515304842963815f, 0.0018142787739634514f, 0.001737514277920127f, 0.0015229795826599002f, 0.0014892768813297153f, 0.0015496540581807494f, 0.001454528421163559f, 0.0009989214595407248f, 0.0023297802545130253f, 0.0012702576350420713f, 0.0014464337145909667f, 0.0014341280329972506f, 0.001651101280003786f, 0.001386157819069922f, 0.0016033095307648182f, 0.0013484724331647158f, 0.0010078208288177848f, 0.0011772369034588337f, 0.0019200415117666125f, 0.0013751763617619872f, 0.0016504188533872366f, 0.0018176696030423045f, 0.0015405386220663786f, 0.0011349879205226898f, 0.0013716246467083693f, 0.0013442619238048792f, 0.001273765112273395f, 0.0015518106520175934f, 0.0012763714184984565f, 0.0015799958491697907f, 0.0015879696002230048f, 0.0018232022412121296f, 0.0016252851346507668f, 0.0016233986243605614f, 0.002277129329741001f, 0.001433915225788951f, 0.0015143560012802482f, 0.0017389011336490512f, 0.001269906759262085f, 0.0015909955836832523f, 0.001662550144828856f);
static const ai_layer_format_type conv2d_107_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 pool_110_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 pool_110_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 pool_110_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 pool_110_l_pool_size_1_const_u16 = 13;
static const ai_u16 pool_110_l_pool_size_0_const_u16 = 13;
static const ai_u16 pool_110_l_legacy_pool_pad_1_const_u16 = 6;
static const ai_u16 pool_110_l_legacy_pool_pad_0_const_u16 = 6;
static const ai_u16 pool_110_l_pool_stride_1_const_u16 = 1;
static const ai_u16 pool_110_l_pool_stride_0_const_u16 = 1;
static const ai_u16 pool_110_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 pool_110_t_out_0_shape_h_const_u16 = 15;
static const ai_i8 pool_110_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 pool_110_t_out_0_fmt_zero_const_s8 = -128;

static const ai_u16 pool_109_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 pool_109_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 pool_109_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 pool_109_l_pool_size_1_const_u16 = 9;
static const ai_u16 pool_109_l_pool_size_0_const_u16 = 9;
static const ai_u16 pool_109_l_legacy_pool_pad_1_const_u16 = 4;
static const ai_u16 pool_109_l_legacy_pool_pad_0_const_u16 = 4;
static const ai_u16 pool_109_l_pool_stride_1_const_u16 = 1;
static const ai_u16 pool_109_l_pool_stride_0_const_u16 = 1;
static const ai_u16 pool_109_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 pool_109_t_out_0_shape_h_const_u16 = 15;
static const ai_i8 pool_109_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 pool_109_t_out_0_fmt_zero_const_s8 = -128;

static const ai_u16 pool_108_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 pool_108_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 pool_108_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 pool_108_l_pool_size_1_const_u16 = 5;
static const ai_u16 pool_108_l_pool_size_0_const_u16 = 5;
static const ai_u16 pool_108_l_legacy_pool_pad_1_const_u16 = 2;
static const ai_u16 pool_108_l_legacy_pool_pad_0_const_u16 = 2;
static const ai_u16 pool_108_l_pool_stride_1_const_u16 = 1;
static const ai_u16 pool_108_l_pool_stride_0_const_u16 = 1;
static const ai_u16 pool_108_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 pool_108_t_out_0_shape_h_const_u16 = 15;
static const ai_i8 pool_108_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 pool_108_t_out_0_fmt_zero_const_s8 = -128;


static const ai_u16 conv2d_112_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_112_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_112_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_112_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_112_t_in_0_shape_ch_const_u16 = 512;
static const ai_u16 conv2d_112_t_out_0_shape_ch_const_u16 = 256;
static const ai_i8 conv2d_112_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_112_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_112_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_112_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_112_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.00106046290602535f, 0.0006186332320794463f, 0.0007687507895752788f, 0.0006636381149291992f, 0.0009671472944319248f, 0.0009813338983803988f, 0.0017026554560288787f, 0.0008292485144920647f, 0.0011649737134575844f, 0.0009233137825503945f, 0.0007603775593452156f, 0.0012779653770849109f, 0.0008414550102315843f, 0.0006707910797558725f, 0.0009347082232125103f, 0.0016687287716194987f, 0.0008248854428529739f, 0.0007787359063513577f, 0.00086501199984923f, 0.0011350993299856782f, 0.0010650756303220987f, 0.0008769129053689539f, 0.0009206376853398979f, 0.0007938605849631131f, 0.0007496087346225977f, 0.0014321337221190333f, 0.0006690358859486878f, 0.0010373065015301108f, 0.0012313672341406345f, 0.0008118587429635227f, 0.002509030979126692f, 0.0009958100272342563f, 0.0007432750426232815f, 0.0011230011004954576f, 0.00091223866911605f, 0.0006422551232390106f, 0.0008749588741920888f, 0.001571737346239388f, 0.0011674521956592798f, 0.0015799881657585502f, 0.0012349864700809121f, 0.0028647915460169315f, 0.0007784104091115296f, 0.0010791192762553692f, 0.001533303875476122f, 0.0007059333147481084f, 0.001408774871379137f, 0.0007565795676782727f, 0.0009928931249305606f, 0.0010444022482261062f, 0.0009438592242076993f, 0.0007799349259585142f, 0.0011726032244041562f, 0.001111761899664998f, 0.0007603367557749152f, 0.00045947651960887015f, 0.0008133500814437866f, 0.0005765623063780367f, 0.0010598526569083333f, 0.0007834074203856289f, 0.0011960560223087668f, 0.0008618637803010643f, 0.0012562599731609225f, 0.001177872996777296f, 0.0014500621473416686f, 0.0009831999195739627f, 0.000893266056664288f, 0.0019520067144185305f, 0.0012284310068935156f, 0.0006902556051500142f, 0.0010381556348875165f, 0.0012181063648313284f, 0.0013409320963546634f, 0.001050997176207602f, 0.0011170768411830068f, 0.0008371273870579898f, 0.0010142135433852673f, 0.0006898161373101175f, 0.0007891495479270816f, 0.001733847544528544f, 0.001238908269442618f, 0.000546132680028677f, 0.0011870405869558454f, 0.0008890698081813753f, 0.0009457322303205729f, 0.0010712443618103862f, 0.0012824706500396132f, 0.0006480573210865259f, 0.000790541002061218f, 0.0007977879722602665f, 0.0010846611112356186f, 0.0010828077793121338f, 0.0013392902910709381f, 0.0011094624642282724f, 0.0005760408821515739f, 0.0001562306861160323f, 0.0006921486929059029f, 0.0012035979889333248f, 0.0014399327337741852f, 0.0011764587834477425f, 0.0008495574002154171f, 0.001382769551128149f, 0.0008186377235688269f, 0.0009945653146132827f, 0.0008371669100597501f, 0.0009083066252060235f, 0.0008442726684734225f, 0.0012844238663092256f, 0.0010396832367405295f, 0.0009572747512720525f, 0.0016873707063496113f, 0.001061800285242498f, 0.0007693014922551811f, 0.0006373267970047891f, 0.0007717107655480504f, 0.0013383484911173582f, 0.0016533947782590985f, 0.001786137348972261f, 0.0006623451481573284f, 0.0008760598138906062f, 0.001185092143714428f, 0.0017085947329178452f, 0.0006863196031190455f, 0.0009538635495118797f, 0.0007770003867335618f, 0.0009598374599590898f, 0.0008830513688735664f, 0.0012229213025420904f, 0.0014458609512075782f, 0.0008420871454291046f, 0.0008164780447259545f, 0.00025410804664716125f, 0.0008879578672349453f, 0.000872953562065959f, 0.0009738469962030649f, 0.0011924628634005785f, 0.0007226063753478229f, 0.0008689003880135715f, 0.000638914352748543f, 0.0010961215011775494f, 0.0009726319694891572f, 0.001387575175613165f, 0.0010536210611462593f, 0.0008031472680158913f, 0.0010517017217352986f, 0.0011978500988334417f, 0.0009555671131238341f, 0.0010508677223697305f, 0.0009577908786013722f, 0.001041864394210279f, 0.0013719351263716817f, 0.0009167669923044741f, 0.000956832489464432f, 0.001633073785342276f, 0.0016912042628973722f, 0.0006836943211965263f, 0.0007323714671656489f, 0.0008107081521302462f, 0.0010692086070775986f, 0.000980405486188829f, 0.0007891425048001111f, 0.0010082984808832407f, 0.0015137643786147237f, 0.0006251423619687557f, 0.0008355275494977832f, 0.0012131159892305732f, 0.0007523202220909297f, 0.0008503631688654423f, 0.0016535045579075813f, 0.0011690612882375717f, 0.0008743019425310194f, 0.0005711938720196486f, 0.00102412689011544f, 0.0005706072552129626f, 0.0008303806534968317f, 0.001084588817320764f, 0.001164158689789474f, 0.0008491391781717539f, 0.0007908950210548937f, 0.0011725284857675433f, 0.0015489734942093492f, 0.0006196569884195924f, 0.0007876362651586533f, 0.0018420539563521743f, 0.001001540687866509f, 0.0008871944737620652f, 0.0011030001332983375f, 0.0013253893703222275f, 0.002738561946898699f, 0.0010478831827640533f, 0.0005018051015213132f, 0.0011624697363004088f, 0.0007014722796157002f, 0.000934750190936029f, 0.0007476303726434708f, 0.0006661760271526873f, 0.0007944522658362985f, 0.001293643843382597f, 0.0009114945423789322f, 0.0009932111715897918f, 0.0007330577936954796f, 0.000933483534026891f, 0.0011049789609387517f, 0.0008890387834981084f, 0.0008956893580034375f, 0.0004982184036634862f, 0.0008737711468711495f, 0.0009189257980324328f, 0.0005836653290316463f, 0.0007836846052668989f, 0.0009346784790977836f, 0.0012372599449008703f, 0.001236898940987885f, 0.0008623384637758136f, 0.0008188837091438472f, 0.0008144726743921638f, 0.0010682569118216634f, 0.001644463394768536f, 0.001039119902998209f, 0.0006817019893787801f, 0.0010311123915016651f, 0.0010187800507992506f, 0.0015425784513354301f, 0.0019405499333515763f, 0.0009356617811135948f, 0.001274039619602263f, 0.0009519049781374633f, 0.0014683501794934273f, 0.0010495418682694435f, 0.000808760873042047f, 0.0006865313043817878f, 0.0010079145431518555f, 0.0011208629002794623f, 0.0010217804228886962f, 0.0013398431474342942f, 0.0014640488661825657f, 0.0012225901009514928f, 0.0009827218018472195f, 0.0014871336752548814f, 0.001344498130492866f, 0.0007473581936210394f, 0.001133484998717904f, 0.0006857485277578235f, 0.0006832396029494703f, 0.002076757838949561f, 0.0011112287174910307f, 0.0007802977343089879f, 0.0010788654908537865f, 0.0007542249513790011f, 0.0005138209671713412f, 0.0013150869635865092f, 0.0010761332232505083f, 0.0007602146943099797f, 0.0016249160980805755f, 0.0009318609372712672f, 0.001115844352170825f);
static const ai_layer_format_type conv2d_112_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_123_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_123_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_123_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_123_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_123_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_123_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_123_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_123_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_123_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_123_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_123_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0022690456826239824f, 0.0031872473191469908f, 0.00362060172483325f, 0.0029669376090168953f, 0.0031231255270540714f, 0.0016240878030657768f, 0.002771869534626603f, 0.0027327039279043674f, 0.002418135292828083f, 0.0044534653425216675f, 0.00300986017100513f, 0.0030828015878796577f, 0.003177967155352235f, 0.0026640596333891153f, 0.003564440179616213f, 0.0029669497162103653f, 0.003074417356401682f, 0.002937370678409934f, 0.0032964427955448627f, 0.0015890104696154594f, 0.002928005298599601f, 0.002943335333839059f, 0.0032971659675240517f, 0.002550519071519375f, 0.002726565347984433f, 0.003236088203266263f, 0.0018902553711086512f, 0.002984109800308943f, 0.0030149484518915415f, 0.00365604180842638f, 0.0028640558011829853f, 0.002752050058916211f, 0.0033645753283053637f, 0.00412627262994647f, 0.0031993878073990345f, 0.0024648450780659914f, 0.002511410741135478f, 0.002739822492003441f, 0.003441899549216032f, 0.003145497990772128f, 0.0022953131701797247f, 0.0027658361941576004f, 0.004704782273620367f, 0.0036859894171357155f, 0.0037918477319180965f, 0.0019258636748418212f, 0.0026142888236790895f, 0.0027727901469916105f, 0.002900536637753248f, 0.0027611476834863424f, 0.002439932432025671f, 0.0031843672040849924f, 0.002467307262122631f, 0.0027895099483430386f, 0.0026810788549482822f, 0.0031891088001430035f, 0.00279871909879148f, 0.002888299757614732f, 0.0028686784207820892f, 0.001390649238601327f, 0.003121101763099432f, 0.0032168664038181305f, 0.0029232422821223736f, 0.0018407062161713839f, 0.00323673989623785f, 0.0027950042858719826f, 0.004561494570225477f, 0.004901016131043434f, 0.002621629973873496f, 0.0025270830374211073f, 0.002569196978583932f, 0.002804691670462489f, 0.0020750733092427254f, 0.0030446848832070827f, 0.0027884782757610083f, 0.0018373249331489205f, 0.003909446764737368f, 0.0025628171861171722f, 0.003069814760237932f, 0.003617436159402132f, 0.003463238477706909f, 0.0018128709634765983f, 0.0026328980457037687f, 0.003051558742299676f, 0.0027414090000092983f, 0.0031909833196550608f, 0.0036564997863024473f, 0.00251180911436677f, 0.0018495855620130897f, 0.0032203143928200006f, 0.005307119805365801f, 0.0037428459618240595f, 0.003066666889935732f, 0.002372818998992443f, 0.004703328013420105f, 0.003558211261406541f, 0.004554759245365858f, 0.0034365146420896053f, 0.0034382748417556286f, 0.003505188971757889f, 0.0036634302232414484f, 0.0027932163793593645f, 0.0018921529408544302f, 0.002377525670453906f, 0.001956222578883171f, 0.0030625031795352697f, 0.0025114454329013824f, 0.002898367354646325f, 0.0028489180840551853f, 0.0023796227760612965f, 0.0023572291247546673f, 0.003126968862488866f, 0.00332233146764338f, 0.0026468317955732346f, 0.003549593035131693f, 0.0023897646460682154f, 0.001988236792385578f, 0.00441091600805521f, 0.003591418731957674f, 0.003413913771510124f, 0.002496886532753706f, 0.002447049366310239f, 0.004718710668385029f, 0.003610190935432911f, 0.003191524650901556f, 0.0026996664237231016f, 0.002551129786297679f, 0.0023382932413369417f);
static const ai_layer_format_type conv2d_123_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_113_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_113_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_113_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_113_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_113_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_113_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_113_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_113_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_113_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_113_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_113_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002308288589119911f, 0.0015934481052681804f, 0.0018763499101623893f, 0.0030091519001871347f, 0.0038145841099321842f, 0.0033762401435524225f, 0.0029262539464980364f, 0.0023342042695730925f, 0.0031061216723173857f, 0.004106130450963974f, 0.002484394470229745f, 0.003060044953599572f, 0.00364888459444046f, 0.002545093186199665f, 0.0021963901817798615f, 0.0024422069545835257f, 0.0018415793310850859f, 0.002543816575780511f, 0.0031981682404875755f, 0.002155773574486375f, 0.002527093281969428f, 0.0029090880416333675f, 0.0022890809923410416f, 0.0019518024055287242f, 0.002118437085300684f, 0.0019456895533949137f, 0.0019473327556625009f, 0.004851801786571741f, 0.0020717084407806396f, 0.002497284673154354f, 0.002058511832728982f, 0.002006059279665351f, 0.0022646873258054256f, 0.002527870936319232f, 0.002614784287288785f, 0.002421092242002487f, 0.0037835047114640474f, 0.0029647457413375378f, 0.0020134567748755217f, 0.0020432956516742706f, 0.0022735977545380592f, 0.0026310901157557964f, 0.0025678041856735945f, 0.0022972438018769026f, 0.0027159431483596563f, 0.004266410134732723f, 0.0023972406052052975f, 0.003062701318413019f, 0.0031252128537744284f, 0.0018014340894296765f, 0.0035999766550958157f, 0.0021063212770968676f, 0.002288828371092677f, 0.0015780184185132384f, 0.00270453910343349f, 0.003037181915715337f, 0.003122266847640276f, 0.0034064999781548977f, 0.0018128356896340847f, 0.003735656850039959f, 0.001664908486418426f, 0.0035509688314050436f, 0.003278977470472455f, 0.0024059745483100414f, 0.006145312916487455f, 0.002500542439520359f, 0.002409301232546568f, 0.0020464626140892506f, 0.002450843807309866f, 0.0024285188410431147f, 0.0027170449029654264f, 0.002294838661327958f, 0.0042487322352826595f, 0.003182479413226247f, 0.0024131587706506252f, 0.0020996422972530127f, 0.0028291286434978247f, 0.0023646182380616665f, 0.001972485100850463f, 0.0049082254990935326f, 0.0028061801567673683f, 0.0019135831389576197f, 0.0022197039797902107f, 0.0027181776240468025f, 0.0018867069156840444f, 0.002618146128952503f, 0.0018926243064925075f, 0.0037957746535539627f, 0.002265751827508211f, 0.0030269294511526823f, 0.002095959149301052f, 0.0027363139670342207f, 0.0023171771317720413f, 0.0028970942366868258f, 0.002629729686304927f, 0.002200699644163251f, 0.0027669782284647226f, 0.0023690194357186556f, 0.0024599528405815363f, 0.0016847746446728706f, 0.003396324347704649f, 0.0013295538956299424f, 0.0021921887528151274f, 0.002221091417595744f, 0.003192889504134655f, 0.002954076277092099f, 0.0030926994513720274f, 0.003970603924244642f, 0.0035050553269684315f, 0.0028916613664478064f, 0.002438894473016262f, 0.002532870974391699f, 0.0024064863100647926f, 0.003557103220373392f, 0.0024195013102144003f, 0.0021744626574218273f, 0.0020877583883702755f, 0.0021988442167639732f, 0.002318872371688485f, 0.0029268027283251286f, 0.002549560274928808f, 0.00508018396794796f, 0.0022434904240071774f, 0.002645231783390045f, 0.00448240339756012f, 0.002660150174051523f, 0.003047839505597949f, 0.0019434679998084903f);
static const ai_layer_format_type conv2d_113_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_114_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_114_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_114_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_114_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_114_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_114_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_114_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_114_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_114_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_114_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_114_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.001829377026297152f, 0.0009090134408324957f, 0.001266326056793332f, 0.0009514763951301575f, 0.0018864803714677691f, 0.0010079091880470514f, 0.0030441356357187033f, 0.0008638319559395313f, 0.0037864497862756252f, 0.0020902210380882025f, 0.0021954269614070654f, 0.00078449776628986f, 0.0013975098263472319f, 0.0016915254527702928f, 0.002343765925616026f, 0.0013425271026790142f, 0.0009346138685941696f, 0.0021509325597435236f, 0.0009539371822029352f, 0.0017421338707208633f, 0.002937980694696307f, 0.0011051949113607407f, 0.0023627709597349167f, 0.0014236395945772529f, 0.0017671751556918025f, 0.0016241606790572405f, 0.0017077340744435787f, 0.0021880033891648054f, 0.002974057337269187f, 0.002822394482791424f, 0.0008945305598899722f, 0.0018375444924458861f, 0.0015777058433741331f, 0.0017646308988332748f, 0.0031612601596862078f, 0.0010216875234618783f, 0.0015978215960785747f, 0.0012726708082482219f, 0.002446210477501154f, 0.0015332845505326986f, 0.0021616541780531406f, 0.002577866893261671f, 0.0009346362785436213f, 0.0012601286871358752f, 0.0017380056669935584f, 0.0013559802900999784f, 0.0019342430168762803f, 0.0011024167761206627f, 0.001901949173770845f, 0.0013042897917330265f, 0.004776068963110447f, 0.002548685995861888f, 0.0009597232565283775f, 0.0008664932101964951f, 0.0009926882339641452f, 0.0017680840101093054f, 0.0015620416961610317f, 0.0016942548099905252f, 0.0014295947039499879f, 0.0018363789422437549f, 0.001987047726288438f, 0.0015474720858037472f, 0.001367967575788498f, 0.001227069878950715f, 0.000892374140676111f, 0.0013665072619915009f, 0.001143996836617589f, 0.0009120332542806864f, 0.0018125612987205386f, 0.0018056900007650256f, 0.0016578250797465444f, 0.0015845897141844034f, 0.002509030979126692f, 0.0010899713961407542f, 0.0013673236826434731f, 0.0025662663392722607f, 0.001050590188242495f, 0.002055057790130377f, 0.0014700369210913777f, 0.0014232307439669967f, 0.0012437193654477596f, 0.0016504415543749928f, 0.0018318967195227742f, 0.002640028716996312f, 0.003112938953563571f, 0.002595174126327038f, 0.0023041071835905313f, 0.0016446498921141028f, 0.00147068256046623f, 0.0010501466458663344f, 0.0017888733418658376f, 0.0027293083257973194f, 0.0014407645212486386f, 0.002110021188855171f, 0.0029485728591680527f, 0.0015668849227949977f, 0.002799074165523052f, 0.0010153295006603003f, 0.0023527699522674084f, 0.0016875836299732327f, 0.001087430864572525f, 0.001109175500459969f, 0.0031176116317510605f, 0.0008164778118953109f, 0.0012750370660796762f, 0.0017752432031556964f, 0.0015897391131147742f, 0.002369153080508113f, 0.0008467565639875829f, 0.0014966486487537622f, 0.0013875741278752685f, 0.0015550459502264857f, 0.0035332385450601578f, 0.0015726459678262472f, 0.0029724622145295143f, 0.0017337969038635492f, 0.0022732573561370373f, 0.0034335856325924397f, 0.001508065965026617f, 0.0007889507105574012f, 0.0028934546280652285f, 0.0017840020591393113f, 0.001286451006308198f, 0.000840492662973702f, 0.001189239788800478f, 0.0014137664111331105f, 0.0020089782774448395f, 0.0023934165947139263f);
static const ai_layer_format_type conv2d_114_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_115_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_115_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_115_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_115_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_115_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_115_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_115_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_115_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_115_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_115_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_115_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_115_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_115_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.010576755739748478f, 0.011995919980108738f, 0.01552452240139246f, 0.015538115054368973f, 0.004205141682177782f, 0.007211307995021343f, 0.005102742929011583f, 0.01009924616664648f, 0.0047012935392558575f, 0.003017648821696639f, 0.007661880925297737f, 0.012542787939310074f, 0.003508475376293063f, 0.007312949281185865f, 0.007411106955260038f, 0.018395068123936653f, 0.014268863946199417f, 0.011880530044436455f, 0.018714092671871185f, 0.007455053739249706f, 0.006381710525602102f, 0.007829244248569012f, 0.00572239700704813f, 0.007995774038136005f, 0.004570911638438702f, 0.008916554041206837f, 0.007388693280518055f, 0.011445569805800915f, 0.003823252860456705f, 0.007989379577338696f, 0.014654499478638172f, 0.01614975929260254f, 0.005057123489677906f, 0.006813548970967531f, 0.005994866602122784f, 0.010193346999585629f, 0.008472686633467674f, 0.010181696154177189f, 0.006688718684017658f, 0.014862650074064732f, 0.013682750053703785f, 0.00791187770664692f, 0.010556883178651333f, 0.008574698120355606f, 0.010352848097682f, 0.014517328701913357f, 0.011601794511079788f, 0.01076941005885601f, 0.0063103437423706055f, 0.010910654440522194f, 0.002951535163447261f, 0.009613868780434132f, 0.006808409467339516f, 0.015210370533168316f, 0.021472683176398277f, 0.01188513170927763f, 0.007531770970672369f, 0.0070037576369941235f, 0.009618135169148445f, 0.008363372646272182f, 0.009834359399974346f, 0.00929222721606493f, 0.009437677450478077f, 0.010735010728240013f, 0.018949123099446297f, 0.010322370566427708f, 0.013568447902798653f, 0.013276203535497189f, 0.012154117226600647f, 0.016216585412621498f, 0.007432319223880768f, 0.016884593293070793f, 0.010338222607970238f, 0.018610715866088867f, 0.007819348946213722f, 0.0026284989435225725f, 0.02408735081553459f, 0.01435641385614872f, 0.008259886875748634f, 0.010545892640948296f, 0.013811750337481499f, 0.009164313785731792f, 0.010649924166500568f, 0.004244442097842693f, 0.002966579981148243f, 0.011259392835199833f, 0.006842405069619417f, 0.008186405524611473f, 0.009316792711615562f, 0.024319490417838097f, 0.008938920684158802f, 0.006844416260719299f, 0.01591438800096512f, 0.005810245871543884f, 0.010670216754078865f, 0.015762172639369965f, 0.0030459952540695667f, 0.013862582854926586f, 0.007697601802647114f, 0.010885060764849186f, 0.013213898986577988f, 0.010416354052722454f, 0.011879940517246723f, 0.01570160686969757f, 0.00885081011801958f, 0.013143735937774181f, 0.009171930141746998f, 0.010986719280481339f, 0.014412550255656242f, 0.011906989850103855f, 0.010714784264564514f, 0.01121509075164795f, 0.0051954360678792f, 0.005607659928500652f, 0.005079332273453474f, 0.0075064608827233315f, 0.003971524070948362f, 0.004458320327103138f, 0.010489104315638542f, 0.00659594452008605f, 0.003224931424483657f, 0.01383726391941309f, 0.011395387351512909f, 0.02126564458012581f, 0.010824568569660187f, 0.009693876840174198f, 0.0067831785418093204f, 0.006836822722107172f);
static const ai_u16 conv2d_115_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_115_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_116_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_116_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_116_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_116_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_116_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_116_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_116_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_116_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_116_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_116_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_116_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003719611559063196f, 0.00376673461869359f, 0.002615771722048521f, 0.002210348378866911f, 0.002974492497742176f, 0.0025785421021282673f, 0.0024625654332339764f, 0.0015048738569021225f, 0.004047440830618143f, 0.003187041264027357f, 0.0025346765760332346f, 0.001894941902719438f, 0.0037979858461767435f, 0.002474852604791522f, 0.003051241161301732f, 0.002826693933457136f, 0.002104265848174691f, 0.002256193896755576f, 0.003149367868900299f, 0.002345498651266098f, 0.0024357892107218504f, 0.0024579856544733047f, 0.00310807884670794f, 0.002407166175544262f, 0.0022125851828604937f, 0.0020265046041458845f, 0.0018283671233803034f, 0.00369348400272429f, 0.003234086325392127f, 0.002510516904294491f, 0.0024507869966328144f, 0.0030007087625563145f, 0.003181579988449812f, 0.0018788676243275404f, 0.002400967525318265f, 0.0025463600177317858f, 0.0016899702604860067f, 0.0028409550432115793f, 0.002402651123702526f, 0.002262645401060581f, 0.0034809608478099108f, 0.003386111930012703f, 0.003086291253566742f, 0.0026511771138757467f, 0.002986637642607093f, 0.0031650292221456766f, 0.0017401747172698379f, 0.0019262190908193588f, 0.003958796616643667f, 0.002499185036867857f, 0.002605147659778595f, 0.00230712303891778f, 0.002577370498329401f, 0.0019390488741919398f, 0.002823298331350088f, 0.00270026084035635f, 0.003231341950595379f, 0.0017246691277250648f, 0.0024033579975366592f, 0.0023848279379308224f, 0.0029540890827775f, 0.0025359084829688072f, 0.0024098039139062166f, 0.0027418641839176416f, 0.0034080459736287594f, 0.002134737093001604f, 0.00283834314905107f, 0.0022041795309633017f, 0.0045613013207912445f, 0.0038993628695607185f, 0.00302854273468256f, 0.0023696955759078264f, 0.0037080617621541023f, 0.0035828128457069397f, 0.0030751503072679043f, 0.0021787339355796576f, 0.003257333068177104f, 0.001950840000063181f, 0.0021939075086265802f, 0.0025886816438287497f, 0.004731767810881138f, 0.0024219194892793894f, 0.003026725957170129f, 0.003198912600055337f, 0.00442381901666522f, 0.002932680072262883f, 0.0018789126770570874f, 0.0034310603514313698f, 0.0030143512412905693f, 0.002688287990167737f, 0.0027452241629362106f, 0.0034697193186730146f, 0.0031313521321862936f, 0.0021357592195272446f, 0.0023150257766246796f, 0.0024827138986438513f, 0.0021624863147735596f, 0.002103347796946764f, 0.001402891124598682f, 0.0021243214141577482f, 0.003061312949284911f, 0.004391742404550314f, 0.0021476801484823227f, 0.003616668749600649f, 0.0020348234102129936f, 0.002258082153275609f, 0.0028103101067245007f, 0.002221524016931653f, 0.0030206525698304176f, 0.0020648601930588484f, 0.0018583465134724975f, 0.002677095588296652f, 0.0026916840579360723f, 0.0022243561688810587f, 0.0024644918739795685f, 0.00240562972612679f, 0.003152980701997876f, 0.0032126507721841335f, 0.004812752828001976f, 0.0025246646255254745f, 0.002748380182310939f, 0.001433094497770071f, 0.0024265041574835777f, 0.002004380337893963f, 0.003572202753275633f, 0.0018065389012917876f, 0.0018871281063184142f, 0.0031335651874542236f);
static const ai_layer_format_type conv2d_116_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_117_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_117_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_117_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_117_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_117_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_117_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_117_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_117_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_117_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_117_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_117_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0028777208644896746f, 0.002486702287569642f, 0.0026606740429997444f, 0.0016825521597638726f, 0.0025664172135293484f, 0.0027134185656905174f, 0.0014692487893626094f, 0.001543185324408114f, 0.0027909884229302406f, 0.0023559131659567356f, 0.0024128213990479708f, 0.0024299866054207087f, 0.0026340188924223185f, 0.0011794752208516002f, 0.0018502192106097937f, 0.0036545332986861467f, 0.0011880582896992564f, 0.004109411500394344f, 0.00210746843367815f, 0.001779912388883531f, 0.004537144210189581f, 0.0021363694686442614f, 0.0034447181969881058f, 0.0016856513684615493f, 0.0020640622824430466f, 0.0013764419127255678f, 0.0034176341723650694f, 0.0017532597994431853f, 0.0023431398440152407f, 0.0011713894782587886f, 0.0011086068116128445f, 0.0018784792628139257f, 0.002751260995864868f, 0.0017973956419155002f, 0.0018779569072648883f, 0.003683659015223384f, 0.0010420732432976365f, 0.002529064891859889f, 0.005195030011236668f, 0.0010815489804372191f, 0.001501894323155284f, 0.0045430343598127365f, 0.0028922909405082464f, 0.003341520205140114f, 0.002670431276783347f, 0.001771358773112297f, 0.0019114858005195856f, 0.0015018517151474953f, 0.002022848231717944f, 0.0030341926030814648f, 0.0016479945043101907f, 0.0029808494728058577f, 0.0012825423618778586f, 0.0028835812117904425f, 0.0032232075463980436f, 0.002428272506222129f, 0.003651009639725089f, 0.002117723459377885f, 0.0010955202160403132f, 0.0036269803531467915f, 0.0019368581706658006f, 0.0019739684648811817f, 0.0016652235062792897f, 0.002020446117967367f, 0.0023193014785647392f, 0.0018197486642748117f, 0.0014594892272725701f, 0.0016889723483473063f, 0.002115917159244418f, 0.0014120066771283746f, 0.0036611962132155895f, 0.001397723681293428f, 0.003026022110134363f, 0.002605967689305544f, 0.0030626500956714153f, 0.001486930763348937f, 0.0038376518059521914f, 0.0021341771353036165f, 0.001537811360321939f, 0.0034785259049385786f, 0.0017200491856783628f, 0.0017647388158366084f, 0.002721903147175908f, 0.002085351850837469f, 0.002488172147423029f, 0.0018107794458046556f, 0.0018508073408156633f, 0.0019757531117647886f, 0.0012025261530652642f, 0.001901879208162427f, 0.00199746061116457f, 0.0018024088349193335f, 0.003447864903137088f, 0.002401158446446061f, 0.0009348939056508243f, 0.003117252141237259f, 0.0029059392400085926f, 0.0019940247293561697f, 0.0026952712796628475f, 0.001955596497282386f, 0.002446274273097515f, 0.0010257592657580972f, 0.00212257937528193f, 0.001763027161359787f, 0.002253415994346142f, 0.0027316799387335777f, 0.002977208001539111f, 0.0038337421137839556f, 0.002639020560309291f, 0.0012562396004796028f, 0.0017784005030989647f, 0.0015320192323997617f, 0.0012429340276867151f, 0.0026255277916789055f, 0.0019214751664549112f, 0.001712360535748303f, 0.0018452455988153815f, 0.0031489674001932144f, 0.0021680856589227915f, 0.0016321795992553234f, 0.001745028654113412f, 0.0021230715792626143f, 0.0018036612309515476f, 0.0009378223912790418f, 0.002288592979311943f, 0.0028877242002636194f, 0.0030325832776725292f, 0.0009759716340340674f);
static const ai_layer_format_type conv2d_117_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_118_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_118_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_118_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_118_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_118_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_118_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_118_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_118_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_118_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_118_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_118_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_118_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_118_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.008736868388950825f, 0.0059220208786427975f, 0.012664146721363068f, 0.007111904211342335f, 0.011008063331246376f, 0.01061318814754486f, 0.014635489322245121f, 0.01324816420674324f, 0.012161166407167912f, 0.007061409298330545f, 0.00910333450883627f, 0.007888578809797764f, 0.011147921904921532f, 0.008506549522280693f, 0.006741018500179052f, 0.0030916237737983465f, 0.026975225657224655f, 0.005466179456561804f, 0.008805869147181511f, 0.008431151509284973f, 0.001878069364465773f, 0.00493357889354229f, 0.00418311869725585f, 0.008935898542404175f, 0.01340370811522007f, 0.012107483111321926f, 0.0040850830264389515f, 0.0060150655917823315f, 0.00745462765917182f, 0.020752238109707832f, 0.010294780135154724f, 0.013118548318743706f, 0.005427785683423281f, 0.008433646522462368f, 0.010011870414018631f, 0.005858153570443392f, 0.022583188489079475f, 0.008757065050303936f, 0.0026154760271310806f, 0.011770515702664852f, 0.013611499220132828f, 0.00781658198684454f, 0.010757575742900372f, 0.007996778935194016f, 0.0036598651204258204f, 0.015065365470945835f, 0.00961793027818203f, 0.009430676698684692f, 0.008392183110117912f, 0.007761834654957056f, 0.010213733650743961f, 0.004565448500216007f, 0.01113263238221407f, 0.006234673783183098f, 0.0049825734458863735f, 0.012931758537888527f, 0.003633563406765461f, 0.005331960506737232f, 0.011157138273119926f, 0.0029247167985886335f, 0.011924387887120247f, 0.00850652065128088f, 0.005056062247604132f, 0.00971460435539484f, 0.007575277704745531f, 0.008541801013052464f, 0.006756644695997238f, 0.007671631406992674f, 0.011412586085498333f, 0.012614598497748375f, 0.0034177941270172596f, 0.010810975916683674f, 0.007168199867010117f, 0.008273746818304062f, 0.0054374332539737225f, 0.007564042694866657f, 0.0030599720776081085f, 0.009949973784387112f, 0.006010478362441063f, 0.005535947158932686f, 0.01344793476164341f, 0.0053373887203633785f, 0.006485219579190016f, 0.005024678539484739f, 0.006659765262156725f, 0.015297085978090763f, 0.006391830742359161f, 0.006961755454540253f, 0.015829257667064667f, 0.013425011187791824f, 0.009940226562321186f, 0.008158370852470398f, 0.004491289146244526f, 0.004976888187229633f, 0.010690595954656601f, 0.002984040416777134f, 0.003987596370279789f, 0.008693747222423553f, 0.003148740390315652f, 0.010010616853833199f, 0.004732693079859018f, 0.013477777130901814f, 0.005845052655786276f, 0.011514336802065372f, 0.006095707882195711f, 0.0076500424183905125f, 0.0044685248285532f, 0.006186657585203648f, 0.005314038600772619f, 0.016368988901376724f, 0.0064245834946632385f, 0.010702054016292095f, 0.008512137457728386f, 0.008997507393360138f, 0.007856955751776695f, 0.011398685164749622f, 0.007749033160507679f, 0.008358417078852654f, 0.00893347803503275f, 0.008678567595779896f, 0.00852192472666502f, 0.0052401479333639145f, 0.006827320903539658f, 0.016098756343126297f, 0.012028728611767292f, 0.002713071880862117f, 0.003964499104768038f, 0.007631279528141022f);
static const ai_u16 conv2d_118_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_118_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_119_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_119_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_119_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_119_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_119_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_119_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_119_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_119_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_119_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_119_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_119_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002172464272007346f, 0.0031569201964884996f, 0.002078789286315441f, 0.001806770102120936f, 0.002472054911777377f, 0.002375134965404868f, 0.002959545236080885f, 0.0018358060624450445f, 0.0021125422790646553f, 0.0029151206836104393f, 0.0025106624234467745f, 0.0025117122568190098f, 0.0026291825342923403f, 0.0024184940848499537f, 0.0025708128232508898f, 0.0036563132889568806f, 0.002361063379794359f, 0.0032801174093037844f, 0.0023462388198822737f, 0.0013489493867382407f, 0.0035746796056628227f, 0.0025019149761646986f, 0.0033562590833753347f, 0.002911374904215336f, 0.0025656551588326693f, 0.0026279629673808813f, 0.0020968953613191843f, 0.0021986186038702726f, 0.0021221553906798363f, 0.003048861166462302f, 0.0014914001803845167f, 0.0026531738694757223f, 0.0030313513707369566f, 0.0023423624224960804f, 0.0020122844725847244f, 0.0017723471391946077f, 0.0021228755358606577f, 0.0025535868480801582f, 0.0018414459191262722f, 0.0018486407352611423f, 0.0025263873394578695f, 0.00428308779373765f, 0.00240561761893332f, 0.0027730560395866632f, 0.0019455732544884086f, 0.001646857475861907f, 0.0023646759800612926f, 0.003013752168044448f, 0.0023738304153084755f, 0.0015656201867386699f, 0.0029526541475206614f, 0.0023878756910562515f, 0.0020521697588264942f, 0.002231922931969166f, 0.001605066005140543f, 0.004947795066982508f, 0.002518976340070367f, 0.0038568738382309675f, 0.0031615819316357374f, 0.002647681627422571f, 0.0031762246508151293f, 0.0023936207871884108f, 0.003049758728593588f, 0.0027365311980247498f, 0.0024713980965316296f, 0.00227535143494606f, 0.0028296136297285557f, 0.0021567228250205517f, 0.002861760323867202f, 0.00299146119505167f, 0.0030606654472649097f, 0.001812472240999341f, 0.001917086890898645f, 0.002413308247923851f, 0.003204122418537736f, 0.0025116424076259136f, 0.0030549175571650267f, 0.0019506003009155393f, 0.0028052739799022675f, 0.00311660161241889f, 0.0037230229936540127f, 0.0030487668700516224f, 0.0021834373474121094f, 0.0019757526461035013f, 0.002633495954796672f, 0.002415101509541273f, 0.0023743410129100084f, 0.0023660429287701845f, 0.0030164243653416634f, 0.0031634150072932243f, 0.001807658700272441f, 0.0018720125081017613f, 0.0034866025671362877f, 0.0026366710662841797f, 0.004613703116774559f, 0.0025511786807328463f, 0.0019336144905537367f, 0.001991099212318659f, 0.002018396509811282f, 0.0021964004263281822f, 0.0030574321281164885f, 0.0021539258304983377f, 0.002619001083076f, 0.0016566879348829389f, 0.0022777265403419733f, 0.001814300543628633f, 0.0017019073711708188f, 0.003234680974856019f, 0.00222219992429018f, 0.0027235078159719706f, 0.0021131469402462244f, 0.002056591212749481f, 0.0025649992749094963f, 0.001625233213417232f, 0.0016268384642899036f, 0.001676415093243122f, 0.004157573916018009f, 0.0030098699498921633f, 0.0017274341080337763f, 0.003271683817729354f, 0.002526185242459178f, 0.003009928623214364f, 0.0030378317460417747f, 0.001458668732084334f, 0.0022488757967948914f, 0.0035257479175925255f, 0.002183987060561776f, 0.0019718832336366177f);
static const ai_layer_format_type conv2d_119_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_120_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_120_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_120_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_120_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_120_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_120_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_120_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_120_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_120_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_120_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_120_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0010892560239881277f, 0.0030580293387174606f, 0.0018720425432547927f, 0.0010574657935649157f, 0.0026594141963869333f, 0.001795408083125949f, 0.0010499712079763412f, 0.0019791845697909594f, 0.0036061613354831934f, 0.001391201512888074f, 0.0010118384379893541f, 0.003680824302136898f, 0.000919289537705481f, 0.002195965498685837f, 0.0009189867414534092f, 0.0012771509354934096f, 0.0008471326436847448f, 0.001095629297196865f, 0.0007329328218474984f, 0.0007322464371100068f, 0.001216346980072558f, 0.0009109092643484473f, 0.0018789487658068538f, 0.001431455253623426f, 0.001103130867704749f, 0.0008959793485701084f, 0.0007723142625764012f, 0.000982698518782854f, 0.000979278120212257f, 0.002130253007635474f, 0.0009448223281651735f, 0.001468727714382112f, 0.0015377149684354663f, 0.001556973671540618f, 0.004733261186629534f, 0.0014431445160880685f, 0.0012278716312721372f, 0.0018850980559363961f, 0.0016491464339196682f, 0.0023369002155959606f, 0.001491158502176404f, 0.0034711738117039204f, 0.0033838502131402493f, 0.0017738704336807132f, 0.0011725749354809523f, 0.0024232917930930853f, 0.0015058587305247784f, 0.0027101379819214344f, 0.003160980297252536f, 0.0027598657179623842f, 0.002413284033536911f, 0.002716155257076025f, 0.0027007090393453836f, 0.002758054295554757f, 0.0010742261074483395f, 0.0030080433934926987f, 0.0012043730821460485f, 0.0016796219861134887f, 0.0023863038513809443f, 0.0023840994108468294f, 0.003497947007417679f, 0.001308799022808671f, 0.0020257236901670694f, 0.0029917757492512465f, 0.0010176005307585f, 0.0017776030581444502f, 0.001195227145217359f, 0.0021399473771452904f, 0.004257166758179665f, 0.0014454949414357543f, 0.0015282670501619577f, 0.0021414048969745636f, 0.0014376017497852445f, 0.002328913426026702f, 0.0016301460564136505f, 0.001527324435301125f, 0.001890981220640242f, 0.0027270771097391844f, 0.001282164128497243f, 0.0027117638383060694f, 0.0028057529125362635f, 0.0025098808109760284f, 0.0026144853327423334f, 0.002201744355261326f, 0.0018982980400323868f, 0.0013497956097126007f, 0.0013877619057893753f, 0.004907624796032906f, 0.0026025513652712107f, 0.002033713273704052f, 0.0015227204421535134f, 0.0034335884265601635f, 0.0021894085220992565f, 0.0028626094572246075f, 0.0012438039993867278f, 0.0013708879705518484f, 0.0016234181821346283f, 0.0010133575415238738f, 0.0021846347954124212f, 0.0014227315550670028f, 0.0016706942114979029f, 0.002342267893254757f, 0.0011000549420714378f, 0.0023624782916158438f, 0.0023759207688272f, 0.0010602629045024514f, 0.0013253260403871536f, 0.0018085968913510442f, 0.00386308366432786f, 0.0017933646449819207f, 0.0020024115219712257f, 0.0021541614551097155f, 0.0023830404970794916f, 0.002696068026125431f, 0.0018664788221940398f, 0.0011280833277851343f, 0.003683362388983369f, 0.002053713658824563f, 0.0012631799327209592f, 0.0017548849573358893f, 0.0018331627361476421f, 0.002103993436321616f, 0.004829205572605133f, 0.0031660383101552725f, 0.002803416457027197f, 0.002012587385252118f, 0.002206904347985983f, 0.0014429667498916388f);
static const ai_layer_format_type conv2d_120_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_121_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_121_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_121_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_121_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_121_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_121_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_121_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_121_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_121_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_121_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_121_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_121_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_121_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.009163589216768742f, 0.007503698579967022f, 0.006487066391855478f, 0.009967521764338017f, 0.00331482314504683f, 0.004461722914129496f, 0.006279150024056435f, 0.006423874758183956f, 0.003902750089764595f, 0.00601764814928174f, 0.008750725537538528f, 0.0027490200009196997f, 0.007642053533345461f, 0.0030511373188346624f, 0.01053598802536726f, 0.004085132386535406f, 0.01274841744452715f, 0.005631687119603157f, 0.016734961420297623f, 0.0035470393486320972f, 0.013628395274281502f, 0.010016342625021935f, 0.007525783963501453f, 0.005631369072943926f, 0.01482303161174059f, 0.01182905025780201f, 0.013932432048022747f, 0.012490794993937016f, 0.006719237193465233f, 0.007028905674815178f, 0.012187101878225803f, 0.0035769077949225903f, 0.004723267164081335f, 0.005314245820045471f, 0.005650248844176531f, 0.00791902095079422f, 0.007312603294849396f, 0.011195503175258636f, 0.006051810923963785f, 0.006099467631429434f, 0.006390092894434929f, 0.006037908606231213f, 0.0025793532840907574f, 0.008842525072395802f, 0.007535172626376152f, 0.003812039503827691f, 0.006688311230391264f, 0.0023040124215185642f, 0.002575095510110259f, 0.0055137211456894875f, 0.0062728384509682655f, 0.00965835526585579f, 0.007606379687786102f, 0.0073057203553617f, 0.009108839556574821f, 0.0029429916758090258f, 0.01600652188062668f, 0.005503897089511156f, 0.008878504857420921f, 0.005740649998188019f, 0.007005026564002037f, 0.003498744685202837f, 0.0070629180409014225f, 0.0030753565952181816f, 0.010942833498120308f, 0.009742481634020805f, 0.013255445286631584f, 0.006258366629481316f, 0.0010793189285323024f, 0.011685618199408054f, 0.010407849214971066f, 0.005144748371094465f, 0.004774303175508976f, 0.007870358414947987f, 0.008005243726074696f, 0.007218129467219114f, 0.002590874908491969f, 0.005549553781747818f, 0.012861291877925396f, 0.011895288713276386f, 0.004522331524640322f, 0.006203348282724619f, 0.007009350694715977f, 0.004953261464834213f, 0.01007713470607996f, 0.005356491543352604f, 0.007375530898571014f, 0.0022528343833982944f, 0.01231756154447794f, 0.0053166914731264114f, 0.02273285761475563f, 0.0039005749858915806f, 0.007633809931576252f, 0.005298938136547804f, 0.023580990731716156f, 0.0044676209799945354f, 0.009201282635331154f, 0.013857584446668625f, 0.004123857244849205f, 0.0028291356284171343f, 0.004432702902704477f, 0.0022550481371581554f, 0.015540024265646935f, 0.011068951338529587f, 0.00286499154753983f, 0.008356456644833088f, 0.011361977085471153f, 0.0051732491701841354f, 0.006840910762548447f, 0.006476080976426601f, 0.004567415919154882f, 0.008479440584778786f, 0.008032802492380142f, 0.002872658660635352f, 0.005837871693074703f, 0.015225292183458805f, 0.00391508499160409f, 0.005645079538226128f, 0.007080407347530127f, 0.005651253275573254f, 0.0029960882384330034f, 0.00830932054668665f, 0.003155878745019436f, 0.002067978261038661f, 0.0044959778897464275f, 0.008181247860193253f, 0.010214120149612427f, 0.0062058246694505215f);
static const ai_u16 conv2d_121_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_121_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_122_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_122_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_122_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_122_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_122_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_122_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_122_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_122_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_122_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_122_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_122_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0028829826042056084f, 0.002235882682725787f, 0.001599120325408876f, 0.0017078658565878868f, 0.0014752309070900083f, 0.0022016228176653385f, 0.002292229561135173f, 0.001348087447695434f, 0.0017148115439340472f, 0.002269050804898143f, 0.0010337630519643426f, 0.002178310416638851f, 0.0013791818637400866f, 0.002282035304233432f, 0.002331031020730734f, 0.0013742835726588964f, 0.0022711572237312794f, 0.0015978916781023145f, 0.0016296915709972382f, 0.0011797257466241717f, 0.002107766456902027f, 0.0017435381887480617f, 0.001705977600067854f, 0.0017427032580599189f, 0.0025006025098264217f, 0.002368427813053131f, 0.0017654402181506157f, 0.00328299542888999f, 0.0008643242763355374f, 0.0020224160980433226f, 0.0021744021214544773f, 0.004633685108274221f, 0.0022074305452406406f, 0.0011825875844806433f, 0.0019248860189691186f, 0.0011138005647808313f, 0.002176543464884162f, 0.003447300987318158f, 0.001348185003735125f, 0.0015795534709468484f, 0.0020548489410430193f, 0.002182133961468935f, 0.0015102814650163054f, 0.0033730329014360905f, 0.0015808653552085161f, 0.002341695362702012f, 0.0012582442723214626f, 0.0018626312958076596f, 0.0014639465371146798f, 0.0022778434213250875f, 0.002724637743085623f, 0.0015132507542148232f, 0.0027966643683612347f, 0.0028667112346738577f, 0.002723915968090296f, 0.0009742984548211098f, 0.002116997493430972f, 0.0025171074084937572f, 0.0019398856675252318f, 0.0012599930632859468f, 0.003509588073939085f, 0.002641828265041113f, 0.001595781766809523f, 0.0011812333250418305f, 0.0021849533077329397f, 0.0012212134897708893f, 0.002753171371296048f, 0.002599902218207717f, 0.0012131778057664633f, 0.0021387881133705378f, 0.001941030379384756f, 0.00305640185251832f, 0.001948198419995606f, 0.002235215622931719f, 0.001540813478641212f, 0.0021790715400129557f, 0.0023918524384498596f, 0.0016907068202272058f, 0.001686659874394536f, 0.0009583010687492788f, 0.001620659721083939f, 0.00272046378813684f, 0.0022925189696252346f, 0.00263994000852108f, 0.002537448424845934f, 0.0021377180237323046f, 0.0036329694557935f, 0.0036783653777092695f, 0.003308818908408284f, 0.0029304518830031157f, 0.0037131193093955517f, 0.0006380052655003965f, 0.0015118836890906096f, 0.0029846641700714827f, 0.000906549277715385f, 0.0012856662506237626f, 0.0011428461875766516f, 0.0020153482910245657f, 0.001965696457773447f, 0.0014663070905953646f, 0.002329238224774599f, 0.002275944221764803f, 0.0017456392524763942f, 0.003250269452109933f, 0.0016673969803377986f, 0.0025078486651182175f, 0.0016275278758257627f, 0.0015927469357848167f, 0.0021819788962602615f, 0.0019702804274857044f, 0.0023526542354375124f, 0.002195752924308181f, 0.0018249348504468799f, 0.0040577990002930164f, 0.0033560649026185274f, 0.002548730932176113f, 0.0019932871218770742f, 0.0021531519014388323f, 0.002762028481811285f, 0.0024664660450071096f, 0.0015176532324403524f, 0.003126193303614855f, 0.00145086576230824f, 0.003259548218920827f, 0.003113829530775547f, 0.0017191123915836215f, 0.0029509258456528187f, 0.0029798801988363266f);
static const ai_layer_format_type conv2d_122_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_125_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_125_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_125_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_125_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_125_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_125_t_out_0_shape_ch_const_u16 = 256;
static const ai_i8 conv2d_125_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_125_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_125_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_125_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_125_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0025565859396010637f, 0.0021201802883297205f, 0.0030589974485337734f, 0.0025922374334186316f, 0.003517357399687171f, 0.0010140404338017106f, 0.0017148884944617748f, 0.0024577900767326355f, 0.0016771708615124226f, 0.0012458453420549631f, 0.0006799056427553296f, 0.0031717619858682156f, 0.002096726093441248f, 0.002438661642372608f, 0.002245131181553006f, 0.0023843785747885704f, 0.0015170435653999448f, 0.002160747069865465f, 0.0027730842120945454f, 0.002465015510097146f, 0.0028079019393771887f, 0.0017876160563901067f, 0.002867629984393716f, 0.002520481590181589f, 0.0021761725656688213f, 0.00047796437866054475f, 0.002582853427156806f, 0.0008076485828496516f, 0.0023879415821284056f, 0.0023243327159434557f, 0.003487095469608903f, 0.002070643939077854f, 0.0024355894420295954f, 0.002155302558094263f, 0.001443121931515634f, 0.0015374956419691443f, 0.00204649125225842f, 0.0026885850820690393f, 0.004698328673839569f, 0.0005998010747134686f, 0.002691220957785845f, 0.0015492206439375877f, 0.0016800552839413285f, 0.0007906973478384316f, 0.002409919397905469f, 0.0022095765452831984f, 0.0023844772949814796f, 0.002625697059556842f, 0.0035997077357023954f, 0.001972469035536051f, 0.0013748732162639499f, 0.0010325260227546096f, 0.0020160784479230642f, 0.0017759120091795921f, 0.0016426830552518368f, 0.0007947409758344293f, 0.0032075471244752407f, 0.0011287794914096594f, 0.0019512568833306432f, 0.0010831448016688228f, 0.0017939724493771791f, 0.0019035087898373604f, 0.0026023888494819403f, 0.0030928547494113445f, 0.0025451492983847857f, 0.0024087922647595406f, 0.002868390642106533f, 0.0010396677535027266f, 0.0012203090591356158f, 0.001245397492311895f, 0.0015928004868328571f, 0.0018662753282114863f, 0.0021680386271327734f, 0.002393192844465375f, 0.0022474625147879124f, 0.0005438481457531452f, 0.0026531917974352837f, 0.0029520499520003796f, 0.0029600639827549458f, 0.0018987194634974003f, 0.002007214119657874f, 0.002280621323734522f, 0.002828997792676091f, 0.0021447716280817986f, 0.003272969275712967f, 0.0011827012058347464f, 0.0030458164401352406f, 0.001094804727472365f, 0.0027835508808493614f, 0.0029126156587153673f, 0.0017704927595332265f, 0.002512506442144513f, 0.0017472533509135246f, 0.0015568542294204235f, 0.002539058681577444f, 0.0023119195830076933f, 0.0017669863300397992f, 0.002504032338038087f, 0.003417086089029908f, 0.0027518756687641144f, 0.0011989903869107366f, 0.001999912317842245f, 0.0014830392319709063f, 0.001830301946029067f, 0.0016490996349602938f, 0.0011303515639156103f, 0.0013376123970374465f, 0.0015544465277343988f, 0.0013648553285747766f, 0.0014839197974652052f, 0.00198890408501029f, 0.0017143900040537119f, 0.0027167019434273243f, 0.0030205552466213703f, 0.001584596117027104f, 0.0023656298872083426f, 0.0023242346942424774f, 0.004385831765830517f, 0.0013922486687079072f, 0.003356239292770624f, 0.0016553960740566254f, 0.0011988398618996143f, 0.0010665904264897108f, 0.002246445044875145f, 0.0019295375095680356f, 0.0006910100346431136f, 0.0012611536076292396f, 0.001995679223909974f, 0.0028461450710892677f, 0.0018313095206394792f, 0.0020954168867319822f, 0.0009334945352748036f, 0.0016727381153032184f, 0.0012037161504849792f, 0.003401190275326371f, 0.0008338260231539607f, 0.0007693683146499097f, 0.0010260962881147861f, 0.002879392821341753f, 0.001973335165530443f, 0.0009351407643407583f, 0.002241778653115034f, 0.0033098827116191387f, 0.002013556659221649f, 0.00030215259175747633f, 0.001100229099392891f, 0.00218765065073967f, 0.0031165042892098427f, 0.0024851246271282434f, 0.002231491496786475f, 0.0030371902976185083f, 0.0009212138829752803f, 0.0020193851087242365f, 0.0010525383986532688f, 0.0007479182677343488f, 0.0013334373943507671f, 0.0016723359003663063f, 0.0023900321684777737f, 0.0025794287212193012f, 0.001675063045695424f, 0.0008263169438578188f, 0.001983011607080698f, 0.0021643175277858973f, 0.0023788725957274437f, 0.0019724431913346052f, 0.0035661535803228617f, 0.001924521173350513f, 0.0025577042251825333f, 0.003376876702532172f, 0.0030628459062427282f, 0.002432588953524828f, 0.0028278024401515722f, 0.001419993001036346f, 0.002442504046484828f, 0.001953616039827466f, 0.0017429038416594267f, 0.002142713638022542f, 0.0027689053677022457f, 0.0024084853939712048f, 0.001447579707019031f, 0.002022076863795519f, 0.000760973896831274f, 0.0008379084756597877f, 0.0031209366861730814f, 0.0014135498786345124f, 0.0031580645591020584f, 0.0023033800534904003f, 0.0015051773516461253f, 0.0027424581348896027f, 0.003053820226341486f, 0.0023870805744081736f, 0.0009371749474667013f, 0.0024243714287877083f, 0.0014752070419490337f, 0.001251548994332552f, 0.0033832252956926823f, 0.0010429704561829567f, 0.002891045995056629f, 0.0026463314425200224f, 0.0026898719370365143f, 0.0020588950719684362f, 0.002016711048781872f, 0.0036256953608244658f, 0.0025638663209974766f, 0.0018729637376964092f, 0.0012613465078175068f, 0.002537485910579562f, 0.0015938050346449018f, 0.0019279811531305313f, 0.00116264121606946f, 0.0006597191677428782f, 0.002308916300535202f, 0.002563907066360116f, 0.002484086900949478f, 0.0006579826585948467f, 0.0013969858409836888f, 0.001283126650378108f, 0.0021488936617970467f, 0.0018720135558396578f, 0.001050823018886149f, 0.001922828028909862f, 0.0006798349204473197f, 0.002014715690165758f, 0.0013054304290562868f, 0.002077439334243536f, 0.000941495702136308f, 0.0028444428462535143f, 0.0018963344627991319f, 0.0009244423126801848f, 0.003412079531699419f, 0.0024325279518961906f, 0.0019401134923100471f, 0.0015878905542194843f, 0.0008991885697469115f, 0.0013421851908788085f, 0.0012023295275866985f, 0.002272701356559992f, 0.00277733220718801f, 0.0018411336932331324f, 0.000327801302773878f, 0.00228828564286232f, 0.002827391494065523f, 0.0028803693130612373f, 0.0008398896898142993f, 0.001408049720339477f, 0.0018509674118831754f, 0.0019676159135997295f, 0.002712762448936701f, 0.0009086455102078617f, 0.0027395791839808226f, 0.0020774397999048233f, 0.0014456729404628277f, 0.0031726055312901735f, 0.002813913393765688f, 0.000810401514172554f, 0.0011312173446640372f);
static const ai_layer_format_type conv2d_125_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_126_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_126_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_126_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_126_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_126_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_126_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_126_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_126_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_126_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_126_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_126_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0018205351661890745f, 0.001516805961728096f, 0.002627992769703269f, 0.0011627327185124159f, 0.0011121203424409032f, 0.002405479783192277f, 0.0008858434739522636f, 0.0018624101066961884f, 0.0022604649420827627f, 0.002032774267718196f, 0.0022007133811712265f, 0.0010399541351944208f, 0.0030198150780051947f, 0.0015300108352676034f, 0.0016589206643402576f, 0.0015268312999978662f, 0.0011005023261532187f, 0.0018437356920912862f, 0.0013981530210003257f, 0.0012644166126847267f, 0.0015697453636676073f, 0.0009690726874396205f, 0.0019338837591931224f, 0.0015653613954782486f, 0.002218379871919751f, 0.0028047936502844095f, 0.0012640838976949453f, 0.0013722169678658247f, 0.0013158710207790136f, 0.0016452049603685737f, 0.0014232819667086005f, 0.0018708278657868505f, 0.0018810068722814322f, 0.0017859614454209805f, 0.0019980103243142366f, 0.0013959334464743733f, 0.0024082993622869253f, 0.0012987337540835142f, 0.0017873294418677688f, 0.0008704500505700707f, 0.0010131270391866565f, 0.0030403723940253258f, 0.0006835790118202567f, 0.004323386587202549f, 0.0015543597983196378f, 0.0009858052944764495f, 0.0025014784187078476f, 0.0029575517401099205f, 0.0014512318884953856f, 0.0015151670668274164f, 0.0007824708591215312f, 0.001127011375501752f, 0.0010021553607657552f, 0.0019404841586947441f, 0.0013057186733931303f, 0.0008590738871134818f, 0.0014199328143149614f, 0.0008037060033529997f, 0.0019624163396656513f, 0.0016886598896235228f, 0.0009542660554870963f, 0.0017881960375234485f, 0.0011798697523772717f, 0.0018566455692052841f, 0.0019866330549120903f, 0.0020692048128694296f, 0.0014269610401242971f, 0.0013839330058544874f, 0.00237732264213264f, 0.0013265640009194613f, 0.001470300368964672f, 0.0024754207115620375f, 0.0012887978227809072f, 0.001084831659682095f, 0.0016833501867949963f, 0.001329077989794314f, 0.0012594135478138924f, 0.0012498559663072228f, 0.0012387081515043974f, 0.0014502577250823379f, 0.0017181315924972296f, 0.0027008773759007454f, 0.0012724400730803609f, 0.0014709339011460543f, 0.002479970920830965f, 0.0017835376784205437f, 0.002078568795695901f, 0.0023419868666678667f, 0.00138008501380682f, 0.003027424681931734f, 0.0019632522016763687f, 0.00242720078676939f, 0.002073825104162097f, 0.0022524811793118715f, 0.000988090643659234f, 0.003860424505546689f, 0.001803961698897183f, 0.002634945558384061f, 0.0012841171119362116f, 0.0010231389896944165f, 0.0012971267569810152f, 0.0018989797681570053f, 0.0013158646179363132f, 0.0014316221931949258f, 0.000934271898586303f, 0.0014851295854896307f, 0.0024596278090029955f, 0.0011711149709299207f, 0.0011662158649414778f, 0.0017619547434151173f, 0.001590449595823884f, 0.001150549971498549f, 0.0014599780552089214f, 0.0015252397861331701f, 0.0011349460110068321f, 0.0020293351262807846f, 0.001577385002747178f, 0.0017530403565615416f, 0.0017862605163827538f, 0.00129339296836406f, 0.002016584388911724f, 0.002124892547726631f, 0.0021026183385401964f, 0.0010131692979484797f, 0.001911144470795989f, 0.001634957268834114f, 0.001397512387484312f, 0.0028032020200043917f);
static const ai_layer_format_type conv2d_126_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;



static const ai_u16 conv2d_139_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_139_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_139_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_139_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_139_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_139_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_139_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_139_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_139_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_139_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_139_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002125800820067525f, 0.0019218239467591047f, 0.0015648141270503402f, 0.0019252748461440206f, 0.00159378198441118f, 0.0019558416679501534f, 0.0022113334853202105f, 0.0029841919895261526f, 0.0022685094736516476f, 0.0021710870787501335f, 0.0017063701525330544f, 0.0015658856136724353f, 0.0014950876357033849f, 0.0018156383885070682f, 0.0024154800921678543f, 0.0013045243686065078f, 0.002016479382291436f, 0.001959444722160697f, 0.0011947855819016695f, 0.000859911844599992f, 0.00253112381324172f, 0.0020353887230157852f, 0.0012374010402709246f, 0.0013473276048898697f, 0.001669917139224708f, 0.0020358192268759012f, 0.002190503291785717f, 0.001128872507251799f, 0.0013293526135385036f, 0.001879482064396143f, 0.002031890442594886f, 0.002151579363271594f, 0.0022271478082984686f, 0.0008825364056974649f, 0.0022118110209703445f, 0.0011768065160140395f, 0.0026877871714532375f, 0.0013331682421267033f, 0.0034722525160759687f, 0.0024462388828396797f, 0.0009238601778633893f, 0.0019184573320671916f, 0.0014476142823696136f, 0.0013631192268803716f, 0.001007154118269682f, 0.0012405882589519024f, 0.0007775604026392102f, 0.0017142550786957145f, 0.0011536250822246075f, 0.0022415798157453537f, 0.0029016979970037937f, 0.001957046100869775f, 0.0021231540013104677f, 0.0022437458392232656f, 0.0012849565828219056f, 0.0021531798411160707f, 0.001452666474506259f, 0.00205900683067739f, 0.0038616834208369255f, 0.0010922062210738659f, 0.0015496574342250824f, 0.0018493590177968144f, 0.0012787890154868364f, 0.0012004056479781866f);
static const ai_layer_format_type conv2d_139_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_129_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_129_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_129_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_129_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_129_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_129_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_129_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_129_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_129_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_129_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_129_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0015609234105795622f, 0.001420566695742309f, 0.0014199843863025308f, 0.0012336099753156304f, 0.0015949183143675327f, 0.001781486440449953f, 0.001688460586592555f, 0.0021177870221436024f, 0.001365898409858346f, 0.0012086312053725123f, 0.0015132654225453734f, 0.0009489528019912541f, 0.0016803299076855183f, 0.002347990171983838f, 0.0010972135933116078f, 0.0013402540935203433f, 0.001774701289832592f, 0.0037494220305234194f, 0.00209159217774868f, 0.0014569559134542942f, 0.0027427964378148317f, 0.000924549822229892f, 0.0009398817783221602f, 0.0008452287293039262f, 0.002177371410652995f, 0.00255399476736784f, 0.0017279486637562513f, 0.0014571379870176315f, 0.0014297609450295568f, 0.0028390686493366957f, 0.002878709929063916f, 0.0013207468437030911f, 0.001407531788572669f, 0.0012930160155519843f, 0.0012342225527390838f, 0.0013740694848820567f, 0.0011367545230314136f, 0.0019823273178189993f, 0.0008252995903603733f, 0.0012942770263180137f, 0.0010278144618496299f, 0.0018430459313094616f, 0.001504751737229526f, 0.0012821462005376816f, 0.0010705784661695361f, 0.001430200063623488f, 0.0013960732612758875f, 0.0015067551285028458f, 0.002448205603286624f, 0.001276725553907454f, 0.0014192498056218028f, 0.001193152624182403f, 0.00154329021461308f, 0.0015968035440891981f, 0.001191600225865841f, 0.002475100802257657f, 0.002073052804917097f, 0.0011274443240836263f, 0.002085988176986575f, 0.0017970764311030507f, 0.0008454045164398849f, 0.0018370046745985746f, 0.0014986024470999837f, 0.0013190429890528321f);
static const ai_layer_format_type conv2d_129_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_130_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_130_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_130_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_130_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_130_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_130_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_130_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_130_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_130_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_130_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_130_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002153246896341443f, 0.0012913285754621029f, 0.004955732729285955f, 0.0019589848816394806f, 0.001422192552126944f, 0.0023470635060220957f, 0.0024444495793431997f, 0.0023726620711386204f, 0.0024365747813135386f, 0.0038524060510098934f, 0.0020369396079331636f, 0.002206718549132347f, 0.006118989549577236f, 0.0013019151519984007f, 0.0021074663382023573f, 0.001253587077371776f, 0.003444561269134283f, 0.0027960112784057856f, 0.0014577592955902219f, 0.0018087263451889157f, 0.0026395267341285944f, 0.002266007475554943f, 0.002575206570327282f, 0.0008589939679950476f, 0.00196897704154253f, 0.0029266527853906155f, 0.002529117278754711f, 0.0017971573397517204f, 0.002124990802258253f, 0.0015236303443089128f, 0.0012273918837308884f, 0.003175455844029784f, 0.0026333979330956936f, 0.0024547583889216185f, 0.0037855326663702726f, 0.0024909942876547575f, 0.0016871303087100387f, 0.005952963139861822f, 0.0031405282206833363f, 0.0029150834307074547f, 0.0013636129442602396f, 0.001116815721616149f, 0.001860688324086368f, 0.0012136755976825953f, 0.0017272194381803274f, 0.003126370720565319f, 0.0034739726688712835f, 0.0011184840695932508f, 0.005765797570347786f, 0.0014828937128186226f, 0.002996056107804179f, 0.0019919495098292828f, 0.0019256046507507563f, 0.0016357011627405882f, 0.0014081742847338319f, 0.003910747356712818f, 0.005152242723852396f, 0.0028330811765044928f, 0.0009879606077447534f, 0.0018440515268594027f, 0.002222310286015272f, 0.0014345117378979921f, 0.0029851901344954967f, 0.0013616550713777542f);
static const ai_layer_format_type conv2d_130_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_131_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_131_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_131_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_131_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_131_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_131_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_131_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_131_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_131_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_131_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_131_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_131_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_131_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003441805485635996f, 0.012250655330717564f, 0.007316503208130598f, 0.006562795490026474f, 0.007971100509166718f, 0.005152221769094467f, 0.0044279261492192745f, 0.010813383385539055f, 0.0069422232918441296f, 0.007266980595886707f, 0.01177916955202818f, 0.0026680261362344027f, 0.006501642521470785f, 0.007333163172006607f, 0.002549500437453389f, 0.009782855398952961f, 0.0037001229356974363f, 0.0025802284944802523f, 0.006492536514997482f, 0.008945463225245476f, 0.007315699942409992f, 0.006812741979956627f, 0.0065853954292833805f, 0.014378172345459461f, 0.0073221647180616856f, 0.004867409821599722f, 0.003751423442736268f, 0.004756883252412081f, 0.010082322172820568f, 0.006737925112247467f, 0.008552215062081814f, 0.014433296397328377f, 0.006900301668792963f, 0.004275568760931492f, 0.004564231261610985f, 0.004378071054816246f, 0.005987601354718208f, 0.003030917374417186f, 0.00827853661030531f, 0.011995349079370499f, 0.006357845384627581f, 0.010822289623320103f, 0.009523272514343262f, 0.011509209871292114f, 0.008303728885948658f, 0.002435510978102684f, 0.007122075650840998f, 0.0169086717069149f, 0.0021374979987740517f, 0.008145379833877087f, 0.006862896028906107f, 0.005192046519368887f, 0.010346032679080963f, 0.010571238584816456f, 0.02256733924150467f, 0.0032492447644472122f, 0.004622488748282194f, 0.00451512448489666f, 0.010884257964789867f, 0.004528513643890619f, 0.004160509444773197f, 0.004472038708627224f, 0.0042331637814641f, 0.009263473562896252f);
static const ai_u16 conv2d_131_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_131_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_132_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_132_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_132_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_132_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_132_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_132_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_132_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_132_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_132_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_132_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_132_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005911445245146751f, 0.003648070152848959f, 0.002664829371497035f, 0.00305999000556767f, 0.003565423423424363f, 0.00311619252897799f, 0.0033955329563468695f, 0.0048622372560203075f, 0.0037739977706223726f, 0.003266655607149005f, 0.004480237141251564f, 0.0027183026541024446f, 0.004773919004946947f, 0.005507478956133127f, 0.003632467007264495f, 0.003016193164512515f, 0.006529556587338448f, 0.004993253853172064f, 0.004106567241251469f, 0.003363601164892316f, 0.0027011092752218246f, 0.004227503668516874f, 0.003793533658608794f, 0.0021279044449329376f, 0.002461215713992715f, 0.0019242860144004226f, 0.002836245810613036f, 0.005023713689297438f, 0.004765271674841642f, 0.003804863430559635f, 0.0036900239065289497f, 0.0028024122584611177f, 0.003699398599565029f, 0.005600342061370611f, 0.0025522205978631973f, 0.004213892854750156f, 0.0027830221224576235f, 0.0027625139337033033f, 0.0030205638613551855f, 0.004635024815797806f, 0.003586277598515153f, 0.004935700446367264f, 0.003626615274697542f, 0.004210785962641239f, 0.0030415442306548357f, 0.002847459865733981f, 0.003204217879101634f, 0.004278930835425854f, 0.004159973468631506f, 0.0030540581792593002f, 0.0025243645068258047f, 0.003839916316792369f, 0.003811250440776348f, 0.004031704738736153f, 0.004696500487625599f, 0.003394839819520712f, 0.003642112948000431f, 0.0038107859436422586f, 0.003278785152360797f, 0.002489840378984809f, 0.0038194593507796526f, 0.00335273751989007f, 0.003943951800465584f, 0.0031366085167974234f);
static const ai_layer_format_type conv2d_132_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_133_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_133_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_133_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_133_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_133_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_133_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_133_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_133_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_133_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_133_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_133_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0014360651839524508f, 0.0016917025204747915f, 0.002016107551753521f, 0.0009258416830562055f, 0.0006965681095607579f, 0.0008361548534594476f, 0.001011078362353146f, 0.0015973573317751288f, 0.0008335824240930378f, 0.0013152548344805837f, 0.0016004510689526796f, 0.001367300981655717f, 0.0019470860715955496f, 0.002782224677503109f, 0.0017510117031633854f, 0.0019902780186384916f, 0.002135501243174076f, 0.0022159127984195948f, 0.0022326961625367403f, 0.0007094513275660574f, 0.002109549008309841f, 0.0017530343029648066f, 0.0037447926588356495f, 0.002107493579387665f, 0.001673252321779728f, 0.003111456986516714f, 0.002713880967348814f, 0.0014237931463867426f, 0.003973659593611956f, 0.001697704428806901f, 0.0020541020203381777f, 0.0016634807689115405f, 0.003199433907866478f, 0.0013234970392659307f, 0.0017066207947209477f, 0.0004494034219533205f, 0.002345480490475893f, 0.0014617260312661529f, 0.0018677969928830862f, 0.001442455337382853f, 0.0027619623579084873f, 0.002059592865407467f, 0.0023389356210827827f, 0.0013574219774454832f, 0.0034725028090178967f, 0.0025606052950024605f, 0.001169033464975655f, 0.0007254938827827573f, 0.0020359305199235678f, 0.0013910543639212847f, 0.0022709660697728395f, 0.0038629670161753893f, 0.002362968632951379f, 0.002305579138919711f, 0.0032918849028646946f, 0.000754320528358221f, 0.0029162538703531027f, 0.0028745236340910196f, 0.0021052954252809286f, 0.0011333365691825747f, 0.0011784321395680308f, 0.003649918595328927f, 0.0014275468420237303f, 0.0024876552633941174f);
static const ai_layer_format_type conv2d_133_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_134_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_134_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_134_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_134_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_134_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_134_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_134_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_134_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_134_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_134_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_134_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_134_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_134_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.017585240304470062f, 0.008621416985988617f, 0.005158758722245693f, 0.02666657790541649f, 0.019306346774101257f, 0.015609823167324066f, 0.011782441288232803f, 0.00746172945946455f, 0.016367439180612564f, 0.015319676138460636f, 0.01551805343478918f, 0.00601896783336997f, 0.010939273051917553f, 0.0039394753985106945f, 0.006959592457860708f, 0.004229262936860323f, 0.006518789101392031f, 0.006910232827067375f, 0.005565030034631491f, 0.012559857219457626f, 0.0060627576895058155f, 0.006213504355400801f, 0.005327010992914438f, 0.003272026777267456f, 0.006363295949995518f, 0.00323325302451849f, 0.004227881785482168f, 0.01623770408332348f, 0.0016144491964951158f, 0.003617875510826707f, 0.006714407820254564f, 0.007887759245932102f, 0.004266032017767429f, 0.00973015557974577f, 0.008224688470363617f, 0.019610416144132614f, 0.011042575351893902f, 0.0077706859447062016f, 0.006530897691845894f, 0.008661708794534206f, 0.0027065647300332785f, 0.005644966382533312f, 0.008475990034639835f, 0.00849718227982521f, 0.003062379779294133f, 0.0035158819518983364f, 0.015034327283501625f, 0.02223510853946209f, 0.005097649525851011f, 0.005512462928891182f, 0.0045683132484555244f, 0.0015728494618088007f, 0.003136782208457589f, 0.0053432960994541645f, 0.007476669270545244f, 0.015495143830776215f, 0.003939709160476923f, 0.002378509845584631f, 0.0033670610282570124f, 0.010277410969138145f, 0.006329266354441643f, 0.0027289551217108965f, 0.006278811488300562f, 0.0037919990718364716f);
static const ai_u16 conv2d_134_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_134_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_135_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_135_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_135_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_135_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_135_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_135_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_135_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_135_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_135_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_135_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_135_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0028682518750429153f, 0.002132885856553912f, 0.0033253077417612076f, 0.004262086469680071f, 0.0038563937414437532f, 0.0035459159407764673f, 0.003363163210451603f, 0.0036841598339378834f, 0.0036365606356412172f, 0.0036870562471449375f, 0.004236977081745863f, 0.002647263929247856f, 0.0046725086867809296f, 0.0038520123343914747f, 0.00248282914981246f, 0.00406687194481492f, 0.002884888555854559f, 0.00377284805290401f, 0.0032591689378023148f, 0.004358857404440641f, 0.0036553055979311466f, 0.0034421351738274097f, 0.0036408179439604282f, 0.004311950411647558f, 0.004442636854946613f, 0.0023675314150750637f, 0.004433091264218092f, 0.003654192667454481f, 0.003146394155919552f, 0.004012939985841513f, 0.003162199631333351f, 0.003147859824821353f, 0.0046394201926887035f, 0.003246544860303402f, 0.003889880608767271f, 0.0027759161312133074f, 0.005074288230389357f, 0.0030693330336362123f, 0.0039671179838478565f, 0.003001108067110181f, 0.0034256642684340477f, 0.004396208096295595f, 0.0038388941902667284f, 0.003383093047887087f, 0.003920816816389561f, 0.002954187337309122f, 0.0021844273433089256f, 0.002961276099085808f, 0.0020052166655659676f, 0.005376247689127922f, 0.0028679952956736088f, 0.004358256701380014f, 0.003572575282305479f, 0.003828657092526555f, 0.003454712452366948f, 0.0035819727927446365f, 0.0024895858950912952f, 0.005616956856101751f, 0.003125068498775363f, 0.0036037201061844826f, 0.0031022403854876757f, 0.00272856536321342f, 0.0057407524436712265f, 0.0023351621348410845f);
static const ai_layer_format_type conv2d_135_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_136_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_136_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_136_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_136_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_136_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_136_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_136_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_136_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_136_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_136_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_136_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0018644171068444848f, 0.0023325702641159296f, 0.003308388404548168f, 0.0022964063100516796f, 0.0015128519153222442f, 0.002326497109606862f, 0.0021929610520601273f, 0.0011766686802729964f, 0.0023111614864319563f, 0.003618131158873439f, 0.0021776307839900255f, 0.004441094119101763f, 0.0021317191421985626f, 0.0015965618658810854f, 0.0011598037090152502f, 0.0020618808921426535f, 0.0033299471251666546f, 0.002663495484739542f, 0.003620357718318701f, 0.0030701695941388607f, 0.00286294799298048f, 0.00539927976205945f, 0.0025103443767875433f, 0.0019277018727734685f, 0.0014868848957121372f, 0.004184117540717125f, 0.0016224868595600128f, 0.000993055640719831f, 0.0023054115008562803f, 0.0008995624375529587f, 0.0011442838003858924f, 0.0032854857854545116f, 0.0020607083570212126f, 0.004309794399887323f, 0.0028354974929243326f, 0.0012939414009451866f, 0.002165351528674364f, 0.003145818831399083f, 0.0010730825597420335f, 0.0029781307093799114f, 0.0029076430946588516f, 0.0014134689699858427f, 0.0013021068880334496f, 0.0018938359571620822f, 0.0009612580761313438f, 0.0015539543237537146f, 0.0011138159316033125f, 0.003303474048152566f, 0.0040570637211203575f, 0.0027534919790923595f, 0.0037117330357432365f, 0.0012929741060361266f, 0.0012020175345242023f, 0.003997224848717451f, 0.0028432446997612715f, 0.0025901375338435173f, 0.0027579001616686583f, 0.001866455771960318f, 0.0026669527869671583f, 0.0023845792748034f, 0.003242504084482789f, 0.0009890656219795346f, 0.0029493675101548433f, 0.0024216310121119022f);
static const ai_layer_format_type conv2d_136_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_137_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_137_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_137_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_137_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_137_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_137_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_137_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_137_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_137_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_137_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_137_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_137_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_137_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.006185595411807299f, 0.005203105043619871f, 0.005249376874417067f, 0.007173511199653149f, 0.009175085462629795f, 0.004901275038719177f, 0.00589792151004076f, 0.010320707224309444f, 0.005810029339045286f, 0.00473253708332777f, 0.007800678256899118f, 0.004381277598440647f, 0.01006702147424221f, 0.004486518912017345f, 0.00992581620812416f, 0.00771426921710372f, 0.00771035673096776f, 0.006987573578953743f, 0.00454401271417737f, 0.006632882170379162f, 0.0070930467918515205f, 0.002462276490405202f, 0.007361224386841059f, 0.006126341409981251f, 0.012025931850075722f, 0.004074854776263237f, 0.004679244011640549f, 0.007762287277728319f, 0.006277258042246103f, 0.009724893607199192f, 0.008257206529378891f, 0.0017318670870736241f, 0.006794473621994257f, 0.0024699021596461535f, 0.006263989955186844f, 0.009927061386406422f, 0.0024748414289206266f, 0.005342103540897369f, 0.011157520115375519f, 0.0038096141070127487f, 0.005926483776420355f, 0.006927541457116604f, 0.020256949588656425f, 0.007593254093080759f, 0.0041856602765619755f, 0.006944728549569845f, 0.0069677638821303844f, 0.004585511516779661f, 0.004564691800624132f, 0.0037907673977315426f, 0.004313780460506678f, 0.0075424290262162685f, 0.011083654128015041f, 0.004381317179650068f, 0.005252372939139605f, 0.0022327397018671036f, 0.004682751838117838f, 0.004230321850627661f, 0.0138929458335042f, 0.004491295199841261f, 0.012023487128317356f, 0.018146051093935966f, 0.003639001864939928f, 0.010207864455878735f);
static const ai_u16 conv2d_137_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_137_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_138_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_138_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_138_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_138_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_138_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_138_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_138_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_138_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_138_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_138_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_138_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003535201773047447f, 0.002949238521978259f, 0.003954363986849785f, 0.003989190328866243f, 0.0050152563489973545f, 0.0025288008619099855f, 0.0038815969601273537f, 0.003804924199357629f, 0.0026992284692823887f, 0.004989242181181908f, 0.00416647270321846f, 0.002124632941558957f, 0.003524381434544921f, 0.0034760090056806803f, 0.002246892312541604f, 0.0033370996825397015f, 0.0033828341402113438f, 0.0042702858336269855f, 0.003982648719102144f, 0.004393239971250296f, 0.003503932384774089f, 0.004191081039607525f, 0.004629509057849646f, 0.0024695931933820248f, 0.0036213514395058155f, 0.002254308434203267f, 0.004986416082829237f, 0.003714472521096468f, 0.003608302678912878f, 0.003803940024226904f, 0.0027943335007876158f, 0.003466954454779625f, 0.003582522738724947f, 0.002946831053122878f, 0.004084266256541014f, 0.0032690581865608692f, 0.0030727828852832317f, 0.0038309996016323566f, 0.0030328542925417423f, 0.005708856508135796f, 0.0027259986381977797f, 0.0033036477398127317f, 0.0032880662474781275f, 0.003479230683296919f, 0.003190207527950406f, 0.002721559489145875f, 0.002924893517047167f, 0.004251697100698948f, 0.003406758652999997f, 0.0027036820538342f, 0.002998081035912037f, 0.0027531294617801905f, 0.0028886853251606226f, 0.0030523957684636116f, 0.004170140251517296f, 0.002784360432997346f, 0.0033573261462152004f, 0.0016830884851515293f, 0.005206994712352753f, 0.0029560900293290615f, 0.0030374848283827305f, 0.004978638608008623f, 0.003059291746467352f, 0.004187572281807661f);
static const ai_layer_format_type conv2d_138_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_141_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_141_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_141_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_141_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_141_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_141_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_141_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_141_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_141_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_141_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_141_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0021794873755425215f, 0.0045028794556856155f, 0.0026871913578361273f, 0.0012645629467442632f, 0.001450113020837307f, 0.0019888312090188265f, 0.002654275158420205f, 0.001575448433868587f, 0.0030603366903960705f, 0.0012798558454960585f, 0.0025875596329569817f, 0.0012682765955105424f, 0.002617646474391222f, 0.0023783324286341667f, 0.0017160825664177537f, 0.0019030997063964605f, 0.0016905303345993161f, 0.0021899808198213577f, 0.002082257764413953f, 0.0024656830355525017f, 0.0018598373280838132f, 0.003060281742364168f, 0.005734216887503862f, 0.0023084913846105337f, 0.003086634213104844f, 0.002292171586304903f, 0.0018551571993157268f, 0.003791018621996045f, 0.002350091002881527f, 0.0023709600791335106f, 0.0018552951514720917f, 0.0010814934503287077f, 0.0012825913727283478f, 0.001422689761966467f, 0.0011858800426125526f, 0.0023076848592609167f, 0.0014745004009455442f, 0.0016572877066209912f, 0.0019068086985498667f, 0.002575157443061471f, 0.0036137979477643967f, 0.0023561292327940464f, 0.003108740085735917f, 0.0017829325515776873f, 0.0025142410304397345f, 0.0014794226735830307f, 0.0037973274011164904f, 0.0010640262626111507f, 0.001576059847138822f, 0.003826051950454712f, 0.0030117016285657883f, 0.0023926340509206057f, 0.002985809464007616f, 0.0015327291330322623f, 0.0030319977086037397f, 0.0012127404334023595f, 0.0019058241741731763f, 0.0017324030632153153f, 0.0018155621364712715f, 0.0017343645449727774f, 0.002171906642615795f, 0.0025681520346552134f, 0.002155009191483259f, 0.0010078167542815208f, 0.0021557873114943504f, 0.0023118192330002785f, 0.0018765793647617102f, 0.0019498644396662712f, 0.0021959019359201193f, 0.0022220632527023554f, 0.0025744813028723f, 0.0025574839673936367f, 0.000986770959571004f, 0.0031879532616585493f, 0.0018289739964529872f, 0.002317683072760701f, 0.0017674786504358053f, 0.001924267504364252f, 0.0014778927434235811f, 0.002825107192620635f, 0.003013305366039276f, 0.0014769099652767181f, 0.002594880759716034f, 0.0013621619436889887f, 0.0026368009857833385f, 0.0017579786945134401f, 0.002337123267352581f, 0.0016776453703641891f, 0.0031117128673940897f, 0.002397910226136446f, 0.0019584728870540857f, 0.0019277276005595922f, 0.0017650886438786983f, 0.002098954049870372f, 0.0035011679865419865f, 0.0013906506355851889f, 0.0019799242727458477f, 0.0034214977640658617f, 0.0020478256046772003f, 0.0027085021138191223f, 0.002254462568089366f, 0.0014834017492830753f, 0.002122818725183606f, 0.0011708157835528255f, 0.0024528687354177237f, 0.0021307484712451696f, 0.0017168906051665545f, 0.0009952457621693611f, 0.004373055882751942f, 0.0014463517582044005f, 0.0018570154206827283f, 0.0016774889081716537f, 0.00205096323043108f, 0.003625753102824092f, 0.001829344779253006f, 0.0017569384071975946f, 0.00233427039347589f, 0.0013478004839271307f, 0.0029069483280181885f, 0.0032406197860836983f, 0.0019029744435101748f, 0.0016090474091470242f, 0.0015290611190721393f, 0.0010945589747279882f, 0.001586765400134027f, 0.0021885596215724945f, 0.002627328736707568f, 0.0027765429113060236f);
static const ai_layer_format_type conv2d_141_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_142_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_142_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_142_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_142_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_142_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_142_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_142_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_142_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_142_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_142_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_142_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0020487718284130096f, 0.0010961034568026662f, 0.0027393142227083445f, 0.0011655124835669994f, 0.0029200648423284292f, 0.0025234899949282408f, 0.0018044740427285433f, 0.0015501028392463923f, 0.002107316628098488f, 0.0014750628033652902f, 0.003081873757764697f, 0.0033650652039796114f, 0.00226127402856946f, 0.0017404379323124886f, 0.0019149885047227144f, 0.002623836975544691f, 0.0025955969467759132f, 0.002252934966236353f, 0.0014409034047275782f, 0.002062644576653838f, 0.0021166903898119926f, 0.0008932655327953398f, 0.0023645414039492607f, 0.0016503543592989445f, 0.002405925653874874f, 0.0019266202580183744f, 0.0011048451997339725f, 0.0021174040157347918f, 0.0018038585549220443f, 0.0022164545953273773f, 0.0021131113171577454f, 0.0015115472488105297f, 0.001979761989787221f, 0.001231703208759427f, 0.0023820148780941963f, 0.0024767955765128136f, 0.0015602705534547567f, 0.001173854456283152f, 0.0014819346833974123f, 0.0021869707852602005f, 0.002246177988126874f, 0.0018119929591193795f, 0.002068465342745185f, 0.0016381451860070229f, 0.0021511875092983246f, 0.0026443121023476124f, 0.0021848820615559816f, 0.002345468383282423f, 0.0016740899300202727f, 0.0020572508219629526f, 0.0015659895725548267f, 0.002115590963512659f, 0.0015113886911422014f, 0.0015252819284796715f, 0.0017812338192015886f, 0.003124047303572297f, 0.0018766445573419333f, 0.0013049670960754156f, 0.001765310182236135f, 0.001954044681042433f, 0.002891312353312969f, 0.001999017084017396f, 0.001549377222545445f, 0.0023937923833727837f);
static const ai_layer_format_type conv2d_142_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;



static const ai_u16 conv2d_155_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_155_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_155_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_155_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_155_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_155_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_155_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_155_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_155_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_155_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_155_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0013378140283748507f, 0.0019236960215494037f, 0.001848134445026517f, 0.0010239887051284313f, 0.0013928106054663658f, 0.0016600866802036762f, 0.0013519037747755647f, 0.0019520442001521587f, 0.002417188137769699f, 0.0015706558478996158f, 0.0030112366657704115f, 0.0014049287419766188f, 0.0010496954200789332f, 0.0017042724648490548f, 0.002996523631736636f, 0.0020312077831476927f, 0.0021814177744090557f, 0.0011487709125503898f, 0.0015089886728674173f, 0.0013652819907292724f, 0.001664761803112924f, 0.0035552303306758404f, 0.0016026573721319437f, 0.0023341309279203415f, 0.0010747791966423392f, 0.0014633359387516975f, 0.0010113588068634272f, 0.0015757546061649919f, 0.0015989394159987569f, 0.0013664570869877934f, 0.0021408204920589924f, 0.0027783848345279694f);
static const ai_layer_format_type conv2d_155_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_145_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_145_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_145_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_145_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_145_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_145_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_145_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_145_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_145_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_145_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_145_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002032150514423847f, 0.0027083177119493484f, 0.002259386470541358f, 0.002591594122350216f, 0.003783491440117359f, 0.0022111148573458195f, 0.002679418306797743f, 0.00256613502278924f, 0.002233875682577491f, 0.0019410414388403296f, 0.0027104741893708706f, 0.0018571714172139764f, 0.0022616442292928696f, 0.0017984053120017052f, 0.002615690929815173f, 0.002997282426804304f, 0.002347976202145219f, 0.0025732952635735273f, 0.0021682060323655605f, 0.002238241722807288f, 0.0018346806755289435f, 0.0026529172901064157f, 0.0028358048293739557f, 0.002388149267062545f, 0.0025872252881526947f, 0.001694953883998096f, 0.00238802470266819f, 0.00325103965587914f, 0.002982000121846795f, 0.0025906478986144066f, 0.001745939371176064f, 0.0031251590698957443f);
static const ai_layer_format_type conv2d_145_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_146_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_146_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_146_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_146_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_146_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_146_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_146_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_146_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_146_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_146_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_146_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004199393093585968f, 0.002012042561545968f, 0.0022429367527365685f, 0.008107326924800873f, 0.003399442881345749f, 0.005151646677404642f, 0.0025759702548384666f, 0.004373544827103615f, 0.0018203961662948132f, 0.005925524979829788f, 0.006159371230751276f, 0.0042343842796981335f, 0.001686846953816712f, 0.0019373467657715082f, 0.0033798422664403915f, 0.004211403429508209f, 0.007088395766913891f, 0.007051732856780291f, 0.00658893259242177f, 0.004346932750195265f, 0.0018924507312476635f, 0.005796416662633419f, 0.007602918893098831f, 0.00715846149250865f, 0.0014441468520089984f, 0.001732192817144096f, 0.005043938755989075f, 0.005041186232119799f, 0.0022127258125692606f, 0.0013958020135760307f, 0.003391816047951579f, 0.004358639009296894f);
static const ai_layer_format_type conv2d_146_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_147_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_147_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_147_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_147_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_147_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_147_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_147_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_147_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_147_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_147_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_147_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_147_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_147_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.006272747181355953f, 0.00841528084129095f, 0.01694764569401741f, 0.006359312683343887f, 0.012172556482255459f, 0.009122241288423538f, 0.005518609192222357f, 0.00812595896422863f, 0.013251330703496933f, 0.01260185893625021f, 0.006200455594807863f, 0.006219377741217613f, 0.01956852898001671f, 0.02108096145093441f, 0.0070221759378910065f, 0.004937773570418358f, 0.00582036143168807f, 0.005923590622842312f, 0.0038865094538778067f, 0.007029326632618904f, 0.023255575448274612f, 0.006637892220169306f, 0.0021887863986194134f, 0.007807415444403887f, 0.018730266019701958f, 0.016290239989757538f, 0.004209198988974094f, 0.0029369427356868982f, 0.008596285246312618f, 0.015000293031334877f, 0.009244885295629501f, 0.01111655868589878f);
static const ai_u16 conv2d_147_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_147_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_148_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_148_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_148_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_148_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_148_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_148_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_148_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_148_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_148_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_148_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_148_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0034185631666332483f, 0.005755233578383923f, 0.004312420729547739f, 0.003587381448596716f, 0.004038679413497448f, 0.005273208487778902f, 0.004203997552394867f, 0.005613913293927908f, 0.0036823817063122988f, 0.005946475546807051f, 0.0036757206544280052f, 0.003172573633491993f, 0.003478508209809661f, 0.003848347580060363f, 0.004748961888253689f, 0.003458130406215787f, 0.004556601867079735f, 0.00366560579277575f, 0.004501292947679758f, 0.00597889581695199f, 0.0045537883415818214f, 0.003959421068429947f, 0.004287498537451029f, 0.004434769507497549f, 0.003538720076903701f, 0.004359803162515163f, 0.004086576867848635f, 0.0057090576738119125f, 0.005169776268303394f, 0.00433089304715395f, 0.0036111685913056135f, 0.006170507986098528f);
static const ai_layer_format_type conv2d_148_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_149_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_149_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_149_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_149_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_149_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_149_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_149_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_149_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_149_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_149_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_149_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002448625862598419f, 0.004265638999640942f, 0.0040104989893734455f, 0.005284491926431656f, 0.0016865491634234786f, 0.00496256398037076f, 0.002204018644988537f, 0.002168771345168352f, 0.003086976706981659f, 0.004183534067124128f, 0.0022268779575824738f, 0.0033147730864584446f, 0.003983780741691589f, 0.001627313788048923f, 0.0012429995695129037f, 0.0029715162236243486f, 0.004070577211678028f, 0.006972436793148518f, 0.0028467325028032064f, 0.004569335374981165f, 0.0016913319705054164f, 0.0024106951896101236f, 0.0031401447486132383f, 0.0020954690407961607f, 0.00041579926619306207f, 0.002440381795167923f, 0.003384161274880171f, 0.0036282334476709366f, 0.005673534236848354f, 0.0041147940792143345f, 0.0019570067524909973f, 0.0036576692946255207f);
static const ai_layer_format_type conv2d_149_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_150_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_150_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_150_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_150_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_150_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_150_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_150_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_150_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_150_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_150_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_150_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_150_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_150_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.008119581267237663f, 0.009144171141088009f, 0.006142360623925924f, 0.005076494067907333f, 0.012423939071595669f, 0.006248419173061848f, 0.009055964648723602f, 0.008958525955677032f, 0.006295870523899794f, 0.006880403961986303f, 0.0038420523051172495f, 0.00348314899019897f, 0.008403144776821136f, 0.013808508403599262f, 0.01267110463231802f, 0.007326376158744097f, 0.004469386767596006f, 0.003223130712285638f, 0.005768172442913055f, 0.0060923113487660885f, 0.01638476736843586f, 0.015443443320691586f, 0.008285599760711193f, 0.007878227159380913f, 0.024123262614011765f, 0.004118010867387056f, 0.010202364064753056f, 0.004947375506162643f, 0.005370675586163998f, 0.009302918799221516f, 0.008932318538427353f, 0.006155900191515684f);
static const ai_u16 conv2d_150_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_150_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_151_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_151_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_151_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_151_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_151_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_151_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_151_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_151_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_151_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_151_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_151_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004541830159723759f, 0.0038494474720209837f, 0.004382507875561714f, 0.005517430137842894f, 0.005900399759411812f, 0.0029890723526477814f, 0.0025740761775523424f, 0.0035757829900830984f, 0.0035956338979303837f, 0.00339209521189332f, 0.005570607725530863f, 0.0027177685406059027f, 0.003683490678668022f, 0.002914398442953825f, 0.004232794512063265f, 0.002852041507139802f, 0.005530069116503f, 0.004075275268405676f, 0.0051565514877438545f, 0.004002777859568596f, 0.004278164356946945f, 0.006135173607617617f, 0.0038537862710654736f, 0.0035048096906393766f, 0.005101027898490429f, 0.005018771160393953f, 0.005037200637161732f, 0.00527634983882308f, 0.00429809233173728f, 0.005507390946149826f, 0.0038113079499453306f, 0.00463936198502779f);
static const ai_layer_format_type conv2d_151_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_152_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_152_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_152_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_152_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_152_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_152_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_152_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_152_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_152_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_152_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_152_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.00038928526919335127f, 0.0015863842563703656f, 0.0010665644658729434f, 0.0022920516785234213f, 0.002677155425772071f, 0.00517157232388854f, 0.0008888676529750228f, 0.0031367361079901457f, 0.0031433459371328354f, 0.002789448481053114f, 0.003080375725403428f, 0.00195467472076416f, 0.002265751827508211f, 0.0018886694451794028f, 0.0037070682737976313f, 0.0038159554824233055f, 0.0018046777695417404f, 0.003005323698744178f, 0.003528136759996414f, 0.0023703756742179394f, 0.0026112778577953577f, 0.0018840542761608958f, 0.005699227564036846f, 0.006527686957269907f, 0.0019500995986163616f, 0.0037203191313892603f, 0.002111762296408415f, 0.0035521560348570347f, 0.0012804573634639382f, 0.0029884525574743748f, 0.004711310379207134f, 0.006557225715368986f);
static const ai_layer_format_type conv2d_152_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_153_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_153_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_153_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_153_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_153_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_153_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_153_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_153_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_153_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_153_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_153_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_153_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_153_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.010724829509854317f, 0.011753275990486145f, 0.011677450500428677f, 0.007450558710843325f, 0.006070288363844156f, 0.0059140827506780624f, 0.01646295003592968f, 0.00592983840033412f, 0.007543455809354782f, 0.003690699813887477f, 0.0048049320466816425f, 0.008687040768563747f, 0.0035963633563369513f, 0.007831488735973835f, 0.006999231409281492f, 0.007803100161254406f, 0.008709444664418697f, 0.004938965197652578f, 0.006667835637927055f, 0.013112110085785389f, 0.007315314840525389f, 0.011608278378844261f, 0.001934852683916688f, 0.0027455242816358805f, 0.0056171114556491375f, 0.00881784688681364f, 0.011281000450253487f, 0.005573279689997435f, 0.01523533184081316f, 0.005521692801266909f, 0.004261529538780451f, 0.0024262722581624985f);
static const ai_u16 conv2d_153_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_153_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_154_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_154_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_154_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_154_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_154_t_in_0_shape_ch_const_u16 = 32;
static const ai_u16 conv2d_154_t_out_0_shape_ch_const_u16 = 32;
static const ai_i8 conv2d_154_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_154_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_154_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_154_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_154_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002071340335533023f, 0.004085936583578587f, 0.0012911156518384814f, 0.004158540163189173f, 0.0037728222087025642f, 0.003622332587838173f, 0.005224026273936033f, 0.005341323092579842f, 0.004419269505888224f, 0.0043807197362184525f, 0.0036939135752618313f, 0.0036043920554220676f, 0.0045642005279660225f, 0.0034231040626764297f, 0.0033680216874927282f, 0.0033885077573359013f, 0.003582738572731614f, 0.003999090287834406f, 0.0017532182391732931f, 0.0025757483672350645f, 0.0022720161359757185f, 0.0046469541266560555f, 0.004246059339493513f, 0.0038778840098530054f, 0.0036140275187790394f, 0.0026990340556949377f, 0.0050218431279063225f, 0.0029936223290860653f, 0.003306146478280425f, 0.0041778115555644035f, 0.003640717826783657f, 0.004886290058493614f);
static const ai_layer_format_type conv2d_154_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_157_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_157_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_157_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_157_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_157_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_157_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_157_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_157_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_157_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_157_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_157_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0018921175505965948f, 0.00196062121540308f, 0.0028071922715753317f, 0.0019796642009168863f, 0.0015957202995195985f, 0.0019373520044609904f, 0.0028649454470723867f, 0.002097924007102847f, 0.0009188765543513f, 0.003599409479647875f, 0.001805782550945878f, 0.0011392554733902216f, 0.0006583131034858525f, 0.0021823705174028873f, 0.0035649153869599104f, 0.002622416242957115f, 0.0026103986892849207f, 0.004639321472495794f, 0.001674644066952169f, 0.0023959556128829718f, 0.000599305029027164f, 0.003762271720916033f, 0.001191857852973044f, 0.001995708327740431f, 0.001039127237163484f, 0.004980874247848988f, 0.0023073588963598013f, 0.002554913517087698f, 0.00053662050049752f, 0.00111800292506814f, 0.00096892163855955f, 0.002883685752749443f, 0.0025281880516558886f, 0.0014720180770382285f, 0.0004139270749874413f, 0.0021546226926147938f, 0.001969106961041689f, 0.0015916102565824986f, 0.0043694740161299706f, 0.003080267459154129f, 0.0006911942618899047f, 0.008782269433140755f, 0.0005364730604924262f, 0.0017169087659567595f, 0.004281377419829369f, 0.0018859116826206446f, 0.0004600535030476749f, 0.0014217497082427144f, 0.002701851539313793f, 0.0019156213384121656f, 0.004541279748082161f, 0.0027593248523771763f, 0.004093964118510485f, 0.003148311749100685f, 0.0030685551464557648f, 0.004665357992053032f, 0.0024731233716011047f, 0.003265858395025134f, 0.0012784810969606042f, 0.002677156124264002f, 0.0007204453577287495f, 0.0016641198890283704f, 0.0021893198136240244f, 0.0013628019951283932f);
static const ai_layer_format_type conv2d_157_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_172_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_172_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_172_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_172_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_172_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_172_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_172_l_stride_1_const_u16 = 2;
static const ai_u16 conv2d_172_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_172_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_172_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_172_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_172_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_172_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.02167840301990509f, 0.0026911827735602856f, 0.006532805506139994f, 0.003305133432149887f, 0.011255952529609203f, 0.004249445628374815f, 0.013456125743687153f, 0.0038593190256506205f, 0.014347066171467304f, 0.007781499065458775f, 0.004542328417301178f, 0.010949794203042984f, 0.018185187131166458f, 0.012796132825314999f, 0.006620905362069607f, 0.005514801014214754f, 0.01887071505188942f, 0.007523184642195702f, 0.015625828877091408f, 0.006800937931984663f, 0.01847904361784458f, 0.0016359026776626706f, 0.01194629818201065f, 0.004546801093965769f, 0.024248933419585228f, 0.001285996870137751f, 0.008677304722368717f, 0.001972038997337222f, 0.03387581929564476f, 0.008380935527384281f, 0.010184995830059052f, 0.002842922694981098f, 0.004153176210820675f, 0.011853957548737526f, 0.04212924465537071f, 0.007270727306604385f, 0.002183799631893635f, 0.006941721308976412f, 0.002589351264759898f, 0.0034679006785154343f, 0.025044098496437073f, 0.002538960427045822f, 0.04138173907995224f, 0.012574894353747368f, 0.00589250773191452f, 0.008872032165527344f, 0.05437566339969635f, 0.0122877461835742f, 0.005138496868312359f, 0.012592359445989132f, 0.0013520336942747235f, 0.00472650770097971f, 0.005974514409899712f, 0.0025055811274796724f, 0.00612980080768466f, 0.003829680848866701f, 0.008188883773982525f, 0.007845885120332241f, 0.012754795141518116f, 0.009793644770979881f, 0.013775667175650597f, 0.009841312654316425f, 0.006199965253472328f, 0.008806982077658176f);
static const ai_u16 conv2d_172_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_172_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_173_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_173_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_173_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_173_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_173_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_173_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_173_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_173_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_173_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_173_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_173_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003855427959933877f, 0.0029869249556213617f, 0.0032531709875911474f, 0.0016314887907356024f, 0.001994834979996085f, 0.0030310507863759995f, 0.0041921865195035934f, 0.0035920334048569202f, 0.002295166254043579f, 0.004031101241707802f, 0.0038779578171670437f, 0.0023967651650309563f, 0.004433248192071915f, 0.0035477960482239723f, 0.0019406054634600878f, 0.002633611671626568f, 0.0034376804251223803f, 0.002998045878484845f, 0.005364521872252226f, 0.0025451791007071733f, 0.00429124990478158f, 0.003590661333873868f, 0.00239589367993176f, 0.004411653149873018f, 0.0032818003091961145f, 0.005997045431286097f, 0.005090836901217699f, 0.0035663950257003307f, 0.0037299904506653547f, 0.004103858955204487f, 0.002435179427266121f, 0.0023227573838084936f, 0.0034799587447196245f, 0.0032089289743453264f, 0.00218257331289351f, 0.002585887210443616f, 0.00332145718857646f, 0.002630901290103793f, 0.004584945272654295f, 0.00380311394110322f, 0.002651150105521083f, 0.002121151890605688f, 0.003186070593073964f, 0.001289716805331409f, 0.0024175262078642845f, 0.003541443729773164f, 0.0036592709366232157f, 0.0038160381373018026f, 0.0026472466997802258f, 0.005656348075717688f, 0.0038240477442741394f, 0.005569654516875744f, 0.0012254818575456738f, 0.003139034379273653f, 0.0025039114989340305f, 0.002693087561056018f, 0.0032884259708225727f, 0.0024261679500341415f, 0.0028283570427447557f, 0.003104368457570672f, 0.002473372733220458f, 0.003107720986008644f, 0.0038021451327949762f, 0.0018854389199987054f);
static const ai_layer_format_type conv2d_173_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_185_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_185_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_185_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_185_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_185_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_185_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_185_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_185_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_185_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_185_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_185_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.001196415862068534f, 0.0024813904892653227f, 0.0014798875199630857f, 0.0023535459768027067f, 0.002031386364251375f, 0.0017920457758009434f, 0.002236456610262394f, 0.003043586388230324f, 0.001602924196049571f, 0.002720791846513748f, 0.002217077650129795f, 0.0016827451763674617f, 0.0013908895198255777f, 0.0018446367466822267f, 0.0027209213003516197f, 0.0017433434259146452f, 0.00227098586037755f, 0.002740456722676754f, 0.0021461574360728264f, 0.0024002715945243835f, 0.0017939001554623246f, 0.002379355486482382f, 0.002899951534345746f, 0.002056325552985072f, 0.0025891547556966543f, 0.002762128598988056f, 0.002522856229916215f, 0.0023725738283246756f, 0.0028816936537623405f, 0.002050768118351698f, 0.0025319550186395645f, 0.0028687738813459873f, 0.002137747360393405f, 0.0038840966299176216f, 0.0026149360928684473f, 0.003108017612248659f, 0.0020941118709743023f, 0.0016735279932618141f, 0.0028739627450704575f, 0.0031335551757365465f, 0.0023169564083218575f, 0.0020197981502860785f, 0.0027437196113169193f, 0.0019344569882377982f, 0.0018193982541561127f, 0.002636314369738102f, 0.0022890614345669746f, 0.0022387115750461817f, 0.0025459942407906055f, 0.0022629478480666876f, 0.0028216771315783262f, 0.0032734957057982683f, 0.0010301220463588834f, 0.002293261932209134f, 0.0027958769351243973f, 0.0019836060237139463f, 0.001055210130289197f, 0.0025138685014098883f, 0.003269003704190254f, 0.0012988923117518425f, 0.0025715676601976156f, 0.0013809346128255129f, 0.0036517649423331022f, 0.0026225196197628975f);
static const ai_layer_format_type conv2d_185_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_175_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_175_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_175_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_175_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_175_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_175_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_175_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_175_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_175_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_175_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_175_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0035060448572039604f, 0.0024988555815070868f, 0.002722919685766101f, 0.002300112973898649f, 0.003536142176017165f, 0.0024756824132055044f, 0.0028777814004570246f, 0.0033594276756048203f, 0.0028357801493257284f, 0.0020859611686319113f, 0.0023044513072818518f, 0.0023016149643808603f, 0.0025685273576527834f, 0.002279627602547407f, 0.002308228751644492f, 0.0032809460535645485f, 0.002936776727437973f, 0.002741414587944746f, 0.002375589217990637f, 0.0026951555628329515f, 0.0025569249410182238f, 0.0024256769102066755f, 0.0018477655248716474f, 0.0022470715921372175f, 0.0019357295241206884f, 0.003396992338821292f, 0.0033847896847873926f, 0.002157822949811816f, 0.002448091749101877f, 0.0029624302405864f, 0.004390411544591188f, 0.0023630543146282434f, 0.0026242246385663748f, 0.0020106760784983635f, 0.0035166519228368998f, 0.0018207691609859467f, 0.0029426056426018476f, 0.00352415326051414f, 0.0029730938840657473f, 0.002220730995759368f, 0.002532392041757703f, 0.003681652480736375f, 0.0020960168913006783f, 0.0019414530834183097f, 0.0033116291742771864f, 0.003316213609650731f, 0.0014701017644256353f, 0.0023544582072645426f, 0.0018183058127760887f, 0.0017829594435170293f, 0.002137117087841034f, 0.0025202427059412003f, 0.0019395260605961084f, 0.0015797873493283987f, 0.0021734368056058884f, 0.0024161485489457846f, 0.005466301925480366f, 0.002115093171596527f, 0.0024358388036489487f, 0.0015174482250586152f, 0.0028341233264654875f, 0.0020764628425240517f, 0.0029903610702604055f, 0.003481383668258786f);
static const ai_layer_format_type conv2d_175_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_176_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_176_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_176_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_176_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_176_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_176_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_176_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_176_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_176_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_176_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_176_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.001451365533284843f, 0.0013674398651346564f, 0.0031096406746655703f, 0.0018853069050237536f, 0.0009978763991966844f, 0.0022069024853408337f, 0.0013107169652357697f, 0.0013116152258589864f, 0.0016491744900122285f, 0.0017493907362222672f, 0.0012617544271051884f, 0.0016199983656406403f, 0.001306000049225986f, 0.000963405123911798f, 0.0011184398317709565f, 0.0020053184125572443f, 0.0010432963026687503f, 0.0013078585034236312f, 0.0012661301298066974f, 0.0011032024631276727f, 0.0009730309247970581f, 0.0008648288785479963f, 0.0018753631738945842f, 0.0008350822026841342f, 0.0011161998845636845f, 0.001916147070005536f, 0.0011865200940519571f, 0.001658713910728693f, 0.0026214001700282097f, 0.0017027190187945962f, 0.002612296026200056f, 0.001636714325286448f, 0.0018038447014987469f, 0.0015059495344758034f, 0.0019457024754956365f, 0.0012517385184764862f, 0.002407659310847521f, 0.002039628103375435f, 0.002214878099039197f, 0.0010847888188436627f, 0.0020156328100711107f, 0.0009155467851087451f, 0.0018700136570259929f, 0.0012462794547900558f, 0.0014561644056811929f, 0.0010375356068834662f, 0.0011500202817842364f, 0.0022281708661466837f, 0.0012697067577391863f, 0.000896865501999855f, 0.001413464779034257f, 0.001592625747434795f, 0.0012204756494611502f, 0.0002183850883739069f, 0.002809828380122781f, 0.0007710997597314417f, 0.0033539163414388895f, 0.0007673584623262286f, 0.0018724063411355019f, 0.0012827026657760143f, 0.0015419708797708154f, 0.0010214848443865776f, 0.0027655987069010735f, 0.001872879103757441f);
static const ai_layer_format_type conv2d_176_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_177_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_177_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_177_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_177_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_177_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_177_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_177_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_177_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_177_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_177_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_177_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_177_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_177_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.01175499428063631f, 0.010543379001319408f, 0.005829208064824343f, 0.008942618034780025f, 0.019731201231479645f, 0.008514300920069218f, 0.014342032372951508f, 0.015157374553382397f, 0.007403528317809105f, 0.01017203088849783f, 0.01488990243524313f, 0.010272572748363018f, 0.027977945283055305f, 0.021638119593262672f, 0.020893648266792297f, 0.007948184385895729f, 0.01781303435564041f, 0.017944088205695152f, 0.01251971535384655f, 0.012707180343568325f, 0.011814221739768982f, 0.02388550341129303f, 0.01243577804416418f, 0.015986263751983643f, 0.010919254273176193f, 0.016644271090626717f, 0.013040374964475632f, 0.016286179423332214f, 0.00961599312722683f, 0.010499721392989159f, 0.00573972100391984f, 0.008664041757583618f, 0.0055989911779761314f, 0.017299627885222435f, 0.014567825011909008f, 0.01812621019780636f, 0.0066238329745829105f, 0.016367794945836067f, 0.007550911977887154f, 0.017906352877616882f, 0.006957585457712412f, 0.019214773550629616f, 0.015484248287975788f, 0.018058618530631065f, 0.016362397000193596f, 0.010323573835194111f, 0.008817680180072784f, 0.008775435388088226f, 0.010436492040753365f, 0.012354424223303795f, 0.01385774277150631f, 0.01037625689059496f, 0.011728108860552311f, 0.016642242670059204f, 0.007547177840024233f, 0.018255218863487244f, 0.0028838200960308313f, 0.02095574513077736f, 0.0116848424077034f, 0.008524573408067226f, 0.01196981593966484f, 0.011898612603545189f, 0.0035151480697095394f, 0.007359605748206377f);
static const ai_u16 conv2d_177_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_177_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_178_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_178_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_178_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_178_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_178_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_178_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_178_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_178_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_178_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_178_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_178_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0035573774948716164f, 0.004134677350521088f, 0.00396120036020875f, 0.007056106347590685f, 0.002767027821391821f, 0.003309202380478382f, 0.0037599888164550066f, 0.004412383772432804f, 0.004069013521075249f, 0.005752519704401493f, 0.0047626374289393425f, 0.003649934660643339f, 0.004254593513906002f, 0.003260304918512702f, 0.002832019003108144f, 0.004303984809666872f, 0.003001598408445716f, 0.0049187312833964825f, 0.0040481919422745705f, 0.003288422478362918f, 0.0026670058723539114f, 0.00246219034306705f, 0.004751218482851982f, 0.0033640030305832624f, 0.009895587339997292f, 0.002515727886930108f, 0.004094108007848263f, 0.005332379601895809f, 0.0029094291385263205f, 0.0041280523873865604f, 0.0041283294558525085f, 0.0034669735468924046f, 0.0036761269439011812f, 0.003757322207093239f, 0.003227492794394493f, 0.00278162001632154f, 0.003426711540669203f, 0.004305592738091946f, 0.0025353622622787952f, 0.004077908117324114f, 0.004530365113168955f, 0.003921498078852892f, 0.004009224008768797f, 0.005963793955743313f, 0.0052878111600875854f, 0.004035986959934235f, 0.0031506733503192663f, 0.0031161231454461813f, 0.004788092337548733f, 0.003073198953643441f, 0.004870095755904913f, 0.0030985884368419647f, 0.004478393122553825f, 0.0037222818937152624f, 0.00328155723400414f, 0.0037268237210810184f, 0.003503944259136915f, 0.005189158953726292f, 0.005169716197997332f, 0.004410460125654936f, 0.004359073005616665f, 0.0047652339562773705f, 0.002966649830341339f, 0.003436127444729209f);
static const ai_layer_format_type conv2d_178_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_179_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_179_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_179_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_179_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_179_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_179_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_179_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_179_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_179_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_179_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_179_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0010351602686569095f, 0.0010526509722694755f, 0.0034351316280663013f, 0.0029864946845918894f, 0.0018263162346556783f, 0.0018230866407975554f, 0.002528724493458867f, 0.0015877687837928534f, 0.0025277503300458193f, 0.002364134881645441f, 0.0017423245590180159f, 0.001536497031338513f, 0.003228597342967987f, 0.002247634343802929f, 0.003205419983714819f, 0.0015547927469015121f, 0.004274753388017416f, 0.0031265257857739925f, 0.0015034354291856289f, 0.002924873260781169f, 0.001955751096829772f, 0.002343102591112256f, 0.0013216432416811585f, 0.001434860285371542f, 0.0027043763548135757f, 0.0013869062531739473f, 0.003252824302762747f, 0.0012090640375390649f, 0.0029205104801803827f, 0.0020757142920047045f, 0.0020965193398296833f, 0.0012521494645625353f, 0.0010881240013986826f, 0.0015711371088400483f, 0.001380608300678432f, 0.00334192905575037f, 0.0007977553177624941f, 0.006223172880709171f, 0.0016133604804053903f, 0.004476762842386961f, 0.0020307081285864115f, 0.0017066259169951081f, 0.0023563022259622812f, 0.0018846255261451006f, 0.0031629656441509724f, 0.0019698769319802523f, 0.0027896587271243334f, 0.0018633132567629218f, 0.0023074352648109198f, 0.0017611588118597865f, 0.0019090655259788036f, 0.0019490602426230907f, 0.0033185251522809267f, 0.0010328841162845492f, 0.004665009211748838f, 0.0010012626880779862f, 0.0038620661944150925f, 0.001133857062086463f, 0.0046007358469069f, 0.0020448348950594664f, 0.001407108036801219f, 0.002458380302414298f, 0.0007798203150741756f, 0.001990676624700427f);
static const ai_layer_format_type conv2d_179_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_180_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_180_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_180_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_180_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_180_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_180_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_180_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_180_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_180_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_180_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_180_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_180_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_180_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.02522272616624832f, 0.01068934891372919f, 0.011038613505661488f, 0.005041458643972874f, 0.012729709036648273f, 0.010734864510595798f, 0.00796351209282875f, 0.01221188809722662f, 0.0066801076754927635f, 0.012348385527729988f, 0.010062521323561668f, 0.01285579614341259f, 0.005801736377179623f, 0.014547012746334076f, 0.003670566948130727f, 0.009899466298520565f, 0.006330911070108414f, 0.007504478096961975f, 0.009099136106669903f, 0.01010898407548666f, 0.006623981520533562f, 0.006307385861873627f, 0.012190860696136951f, 0.007593198679387569f, 0.007825971581041813f, 0.011901937425136566f, 0.0053685675375163555f, 0.015576224774122238f, 0.004885773174464703f, 0.005578366573899984f, 0.008059577085077763f, 0.01005037035793066f, 0.012955895625054836f, 0.011321420781314373f, 0.01316468883305788f, 0.012030382640659809f, 0.01488825585693121f, 0.002946125343441963f, 0.029488209635019302f, 0.0043580494821071625f, 0.01675831340253353f, 0.012301763519644737f, 0.009975152090191841f, 0.013762246817350388f, 0.0059851850382983685f, 0.009391830302774906f, 0.007806424517184496f, 0.006006843876093626f, 0.005755163729190826f, 0.009064358659088612f, 0.013086091727018356f, 0.005405245814472437f, 0.003976861946284771f, 0.017419077455997467f, 0.004605015739798546f, 0.013546187430620193f, 0.0046572634018957615f, 0.011243822984397411f, 0.0035151143092662096f, 0.005600987002253532f, 0.009156038984656334f, 0.0071277623064816f, 0.0072851828299462795f, 0.007208905182778835f);
static const ai_u16 conv2d_180_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_180_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_181_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_181_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_181_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_181_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_181_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_181_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_181_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_181_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_181_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_181_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_181_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0025477877352386713f, 0.0038196768146008253f, 0.004353515803813934f, 0.004040463361889124f, 0.003980172798037529f, 0.0025687296874821186f, 0.0032667110208421946f, 0.0027013022918254137f, 0.004274163395166397f, 0.004009709693491459f, 0.002863761503249407f, 0.0046715340577065945f, 0.004300930071622133f, 0.004140777979046106f, 0.0032058930955827236f, 0.0029744708444923162f, 0.004753104876726866f, 0.003468739101663232f, 0.0030164639465510845f, 0.0027442416176199913f, 0.0034040315076708794f, 0.004273214843124151f, 0.0036665380466729403f, 0.002754692919552326f, 0.003964066971093416f, 0.003414482343941927f, 0.0030109514482319355f, 0.004101161379367113f, 0.0032669228967279196f, 0.003946831915527582f, 0.0036265223752707243f, 0.002925502136349678f, 0.0039528291672468185f, 0.003524496452882886f, 0.0036836061626672745f, 0.004347526002675295f, 0.0024800128303468227f, 0.004221919924020767f, 0.0032818876206874847f, 0.003453162731602788f, 0.003721466287970543f, 0.0034873108379542828f, 0.00462380750104785f, 0.002540863584727049f, 0.002969407243654132f, 0.003547048196196556f, 0.0034313220530748367f, 0.0036614856217056513f, 0.0036472557112574577f, 0.004860507324337959f, 0.003416679333895445f, 0.0039225355722010136f, 0.004649077542126179f, 0.0033689578995108604f, 0.0040631042793393135f, 0.0034992177970707417f, 0.00316153047606349f, 0.0042241341434419155f, 0.0035175648517906666f, 0.003086242126300931f, 0.0024052374064922333f, 0.003876530798152089f, 0.0038606850430369377f, 0.00252039753831923f);
static const ai_layer_format_type conv2d_181_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_182_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_182_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_182_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_182_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_182_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_182_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_182_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_182_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_182_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_182_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_182_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0010253558866679668f, 0.0017036148346960545f, 0.0004094280011486262f, 0.0012332736514508724f, 0.003920886665582657f, 0.004283703397959471f, 0.002667529508471489f, 0.002043222775682807f, 0.0046737222000956535f, 0.0019829438533633947f, 0.001075283158570528f, 0.0027730735018849373f, 0.003087609075009823f, 0.0015649204142391682f, 0.001844325801357627f, 0.0015561275649815798f, 0.004453773144632578f, 0.004019992426037788f, 0.0015706773847341537f, 0.0033049890771508217f, 0.003331970190629363f, 0.0015930932713672519f, 0.0009416107786819339f, 0.0013431961415335536f, 0.0017414935864508152f, 0.0018927737837657332f, 0.0016536569455638528f, 0.0028489576652646065f, 0.004566433373838663f, 0.001594768837094307f, 0.0030910049099475145f, 0.004594909958541393f, 0.003304274519905448f, 0.002668624045327306f, 0.004111407790333033f, 0.0016138412756845355f, 0.001957125961780548f, 0.0041048708371818066f, 0.0022213959600776434f, 0.004006552044302225f, 0.0020047053694725037f, 0.0037586591206490993f, 0.0008883075206540525f, 0.0027663097716867924f, 0.0029224592726677656f, 0.0031786083709448576f, 0.002287771087139845f, 0.0016575036570429802f, 0.002517967252060771f, 0.004417396150529385f, 0.0022629916202276945f, 0.0013198265805840492f, 0.002918003126978874f, 0.004534478764981031f, 0.004829132463783026f, 0.001040854724124074f, 0.002527983859181404f, 0.0016084873350337148f, 0.0013309913920238614f, 0.0037849093787372112f, 0.0037490101531147957f, 0.0015433559892699122f, 0.0011575724929571152f, 0.001991231692954898f);
static const ai_layer_format_type conv2d_182_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_183_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_183_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_183_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_183_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_183_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_183_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_183_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_183_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_183_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_183_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_183_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_183_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_183_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.012089427560567856f, 0.012068991549313068f, 0.016507679596543312f, 0.008995589800179005f, 0.0037370072677731514f, 0.002536085667088628f, 0.004182313568890095f, 0.007780479732900858f, 0.004306202754378319f, 0.006273179780691862f, 0.02598518691956997f, 0.006514525040984154f, 0.008961844258010387f, 0.007268662564456463f, 0.012211131863296032f, 0.011913209222257137f, 0.0028329556807875633f, 0.005101630464196205f, 0.008623265661299229f, 0.009616908617317677f, 0.006020649336278439f, 0.020076273009181023f, 0.009343431331217289f, 0.01090845838189125f, 0.011251247487962246f, 0.010145041160285473f, 0.015068723820149899f, 0.008431700058281422f, 0.0027706711553037167f, 0.009649354964494705f, 0.00552402762696147f, 0.005088795907795429f, 0.002755044959485531f, 0.005534402560442686f, 0.0073092966340482235f, 0.00814737007021904f, 0.007907192222774029f, 0.004232617560774088f, 0.011016719974577427f, 0.0034287634771317244f, 0.006666225381195545f, 0.005124416667968035f, 0.012746091932058334f, 0.006236206274479628f, 0.007620136719197035f, 0.004658238962292671f, 0.00787371676415205f, 0.006391595583409071f, 0.004195605404675007f, 0.004449570085853338f, 0.00821119174361229f, 0.00823802687227726f, 0.0077316840179264545f, 0.0025604611728340387f, 0.005626545753329992f, 0.009876140393316746f, 0.008470392785966396f, 0.007095811422914267f, 0.011421292088925838f, 0.004432586021721363f, 0.00543428398668766f, 0.005784211214631796f, 0.009791315533220768f, 0.006863366346806288f);
static const ai_u16 conv2d_183_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_183_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_184_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_184_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_184_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_184_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_184_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_184_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_184_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_184_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_184_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_184_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_184_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003790106624364853f, 0.0024900215212255716f, 0.00410982733592391f, 0.002208833582699299f, 0.0023025963455438614f, 0.002310078591108322f, 0.003435877850279212f, 0.00222853128798306f, 0.00198043929412961f, 0.0023802262730896473f, 0.0035075596533715725f, 0.0019076188327744603f, 0.0041272942908108234f, 0.003016432048752904f, 0.0036173169501125813f, 0.003308680607005954f, 0.002559407614171505f, 0.0017626953776925802f, 0.002618240425363183f, 0.0033548674546182156f, 0.004003606270998716f, 0.002826531184837222f, 0.002727361861616373f, 0.003444287460297346f, 0.0029804829973727465f, 0.003486911067739129f, 0.002750716870650649f, 0.0023424827959388494f, 0.003819019068032503f, 0.002626413246616721f, 0.0024415161460638046f, 0.002802192233502865f, 0.002943876199424267f, 0.0018867385806515813f, 0.003559153527021408f, 0.0034008536022156477f, 0.0028423306066542864f, 0.0027854798827320337f, 0.00298069859854877f, 0.0024764742702245712f, 0.0034929877147078514f, 0.0033858150709420443f, 0.003979838918894529f, 0.004200689494609833f, 0.003733924590051174f, 0.0016960935899987817f, 0.002775804605334997f, 0.0025614858604967594f, 0.002354311291128397f, 0.002296053571626544f, 0.0020897402428090572f, 0.002906339941546321f, 0.005282192025333643f, 0.0033627564553171396f, 0.0031381172593683004f, 0.003260736120864749f, 0.001815752242691815f, 0.002280128188431263f, 0.003011801280081272f, 0.002590095391497016f, 0.0028356160037219524f, 0.0029817000031471252f, 0.002303511369973421f, 0.0031979642808437347f);
static const ai_layer_format_type conv2d_184_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_187_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_187_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_187_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_187_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_187_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_187_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_187_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_187_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_187_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_187_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_187_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0028593100141733885f, 0.0026743572670966387f, 0.0014674566918984056f, 0.001459980965591967f, 0.0019924810621887445f, 0.0016286076279357076f, 0.002999630058184266f, 0.0022965394891798496f, 0.0014792080037295818f, 0.002161158248782158f, 0.0010728861670941114f, 0.0022698829416185617f, 0.002127076033502817f, 0.002258831635117531f, 0.00233614444732666f, 0.0016076237661764026f, 0.0015599086182191968f, 0.0006681335507892072f, 0.0019785503391176462f, 0.0022695306688547134f, 0.0006811106577515602f, 0.0021062721498310566f, 0.001717161270789802f, 0.0026030000299215317f, 0.002305166097357869f, 0.0023799638729542494f, 0.0014365824172273278f, 0.0016853994457051158f, 0.003415095154196024f, 0.0027709389105439186f, 0.002108304062858224f, 0.004155974369496107f, 0.0030497927218675613f, 0.0027322384994477034f, 0.001536122290417552f, 0.0009750322205945849f, 0.0021556694991886616f, 0.0015400770353153348f, 0.0038485501427203417f, 0.0011905478313565254f, 0.0019503002986311913f, 0.0025765467435121536f, 0.0008107364410534501f, 0.0014745445223525167f, 0.0015976633876562119f, 0.003022187389433384f, 0.0011722675990313292f, 0.0019136490300297737f, 0.0014158975100144744f, 0.0018659414490684867f, 0.0023835054598748684f, 0.002538945758715272f, 0.005616421811282635f, 0.0024324071127921343f, 0.003991890233010054f, 0.002541495719924569f, 0.0008117245160974562f, 0.0011110738851130009f, 0.002010997151955962f, 0.0026672265958040953f, 0.0035625468008220196f, 0.0014185687759891152f, 0.00293642096221447f, 0.004253698047250509f, 0.0014745444059371948f, 0.0014183495659381151f, 0.002074481686577201f, 0.0020929058082401752f, 0.0018880150746554136f, 0.0017313725547865033f, 0.0024643600918352604f, 0.0011554798111319542f, 0.0016813401598483324f, 0.0022693974897265434f, 0.0038988939486443996f, 0.002956606447696686f, 0.0015336379874497652f, 0.002286515897139907f, 0.0025937824975699186f, 0.0014962598215788603f, 0.003675609128549695f, 0.0022252770140767097f, 0.0017654168186709285f, 0.004312753677368164f, 0.00247719488106668f, 0.002942265011370182f, 0.0023479892406612635f, 0.0022532616276293993f, 0.0011991725768893957f, 0.0010825388599187136f, 0.0026159121189266443f, 0.0018095796694979072f, 0.0027466132305562496f, 0.0020949554163962603f, 0.002437387825921178f, 0.0020224277395755053f, 0.0022070349659770727f, 0.000793015758972615f, 0.0020774968434125185f, 0.0018353054765611887f, 0.0015278474893420935f, 0.002405506791546941f, 0.0019264862639829516f, 0.0015441749710589647f, 0.004735844675451517f, 0.0028539332561194897f, 0.002055193530395627f, 0.0020616312976926565f, 0.0015245007816702127f, 0.0038887911941856146f, 0.001216895179823041f, 0.0013393384870141745f, 0.0016916504828259349f, 0.0006144251674413681f, 0.0016840547323226929f, 0.0021793819032609463f, 0.0012631556019186974f, 0.0012209778651595116f, 0.0018776709912344813f, 0.0016549546271562576f, 0.0019166951533406973f, 0.0029265955090522766f, 0.0017144189914688468f, 0.0036098251584917307f, 0.0027486758772283792f, 0.0019768397323787212f, 0.0017497983062639832f, 0.004409105982631445f);
static const ai_layer_format_type conv2d_187_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_202_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_202_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_202_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_202_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_202_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_202_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_202_l_stride_1_const_u16 = 2;
static const ai_u16 conv2d_202_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_202_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_202_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_202_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_202_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_202_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.006697448436170816f, 0.008260873146355152f, 0.006355405785143375f, 0.0025364819448441267f, 0.008542058058083057f, 0.006060384213924408f, 0.004517527297139168f, 0.00473212543874979f, 0.004461411386728287f, 0.0038497739005833864f, 0.00832328386604786f, 0.004480567295104265f, 0.0031487997621297836f, 0.003644405398517847f, 0.005123095586895943f, 0.006952593103051186f, 0.007014923263341188f, 0.01709703728556633f, 0.0033661997877061367f, 0.004796087741851807f, 0.02572159469127655f, 0.0029693827964365482f, 0.005677880719304085f, 0.003203209023922682f, 0.003659321926534176f, 0.006582093425095081f, 0.008404061198234558f, 0.00475802319124341f, 0.006939044687896967f, 0.0005710390978492796f, 0.00451532332226634f, 0.002057355362921953f, 0.00041360073373652995f, 0.004811680875718594f, 0.004036128055304289f, 0.009064736776053905f, 0.006589120719581842f, 0.004875552374869585f, 0.0035359030589461327f, 0.004313790705054998f, 0.010292001068592072f, 0.0016945117386057973f, 0.008623087778687477f, 0.005914814304560423f, 0.005849169101566076f, 0.0039058318361639977f, 0.006867933552712202f, 0.005877457093447447f, 0.0065300073474645615f, 0.004736715462058783f, 0.006824835203588009f, 0.005007836036384106f, 0.003005111590027809f, 0.005957674700766802f, 0.0005703698843717575f, 0.005199340637773275f, 0.010904059745371342f, 0.006154834292829037f, 0.0043198163621127605f, 0.004639472812414169f, 0.0030093544628471136f, 0.006203578785061836f, 0.004264925140887499f, 0.004792317748069763f, 0.015141786076128483f, 0.006441016681492329f, 0.0013301502913236618f, 0.004585132002830505f, 0.006969111505895853f, 0.0038916266057640314f, 0.004645275883376598f, 0.009425912983715534f, 0.006277147680521011f, 0.007904518395662308f, 0.0017225641058757901f, 0.005155746825039387f, 0.005766408517956734f, 0.0034688778687268496f, 0.0029057227075099945f, 0.008048667572438717f, 0.003379104658961296f, 0.000337179284542799f, 0.00482960743829608f, 0.005370829254388809f, 0.004875228740274906f, 0.006050541996955872f, 0.005079643335193396f, 0.0042907134629786015f, 0.010096510872244835f, 0.00766314473003149f, 0.0038785901851952076f, 0.0042661381885409355f, 0.0014628282515332103f, 0.0023355120792984962f, 0.003393473569303751f, 0.005928653292357922f, 0.007858477532863617f, 0.009998639114201069f, 0.0032511812169104815f, 0.007053971290588379f, 0.005440437700599432f, 0.006972867529839277f, 0.008851866237819195f, 0.007308682426810265f, 0.00023798640177119523f, 0.005443045869469643f, 0.005029004067182541f, 0.007954281754791737f, 0.007715816143900156f, 0.004486828111112118f, 0.004648382309824228f, 0.007563863415271044f, 0.010380239225924015f, 0.016022415831685066f, 0.00825561210513115f, 0.005196548067033291f, 0.003012356348335743f, 0.006438752170652151f, 0.004900359082967043f, 0.007324476260691881f, 0.003177757142111659f, 0.0032737220171839f, 0.0038119207601994276f, 0.004593314602971077f, 0.002961787860840559f, 0.007639171555638313f, 0.009289762005209923f, 0.002303058048710227f);
static const ai_u16 conv2d_202_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_202_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_203_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_203_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_203_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_203_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_203_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_203_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_203_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_203_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_203_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_203_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_203_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.00383398006670177f, 0.0020869991276413202f, 0.0023177675902843475f, 0.0022879228927195072f, 0.0021588371600955725f, 0.003335485467687249f, 0.0029309445526450872f, 0.0030882633291184902f, 0.0038774418644607067f, 0.0037397644482553005f, 0.003071930492296815f, 0.003535559866577387f, 0.0035762987099587917f, 0.0035185450688004494f, 0.0031982390210032463f, 0.005766550078988075f, 0.0030140692833811045f, 0.0029429583810269833f, 0.002234912011772394f, 0.0024568999651819468f, 0.0027915213722735643f, 0.004148641601204872f, 0.0031185706611722708f, 0.0036179018206894398f, 0.005006827879697084f, 0.004247341770678759f, 0.003920172341167927f, 0.002562717767432332f, 0.004214372020214796f, 0.0027237320318818092f, 0.002184782875701785f, 0.0036083569284528494f, 0.002332341391593218f, 0.0021757062058895826f, 0.0034092352725565434f, 0.001920308219268918f, 0.0020776751916855574f, 0.0029880728106945753f, 0.003590129315853119f, 0.0027847974561154842f, 0.002283252077177167f, 0.0034477224107831717f, 0.0032096803188323975f, 0.002832521218806505f, 0.0029207791667431593f, 0.004305743146687746f, 0.0027344461996108294f, 0.002558706095442176f, 0.002577458741143346f, 0.004450354725122452f, 0.003435431281104684f, 0.0031290787737816572f, 0.002332007745280862f, 0.003112627426162362f, 0.003027674974873662f, 0.0035468467976897955f, 0.00301903928630054f, 0.0031184882391244173f, 0.002512986771762371f, 0.0029030311852693558f, 0.0033866388257592916f, 0.00340567110106349f, 0.004942175466567278f, 0.003844376653432846f, 0.0037482441402971745f, 0.0033035636879503727f, 0.0037069807294756174f, 0.0035545702558010817f, 0.0034987989347428083f, 0.0038399137556552887f, 0.002937055192887783f, 0.003756697755306959f, 0.0030725859105587006f, 0.002085415879264474f, 0.0034196600317955017f, 0.002831429475918412f, 0.002052287571132183f, 0.0016338784480467439f, 0.0032222175505012274f, 0.0028597016353160143f, 0.002187468810006976f, 0.0036567875649780035f, 0.003948533441871405f, 0.0030285350512713194f, 0.003330338280647993f, 0.002532815095037222f, 0.0026605166494846344f, 0.0015975547721609473f, 0.0025976605247706175f, 0.004436885938048363f, 0.0025846895296126604f, 0.0047200703993439674f, 0.0026889776345342398f, 0.002407024847343564f, 0.004009696654975414f, 0.004238736350089312f, 0.0043119448237121105f, 0.0034229103475809097f, 0.0028390008956193924f, 0.0029324463102966547f, 0.001980627654120326f, 0.0036462668795138597f, 0.0018767992733046412f, 0.003408943535760045f, 0.00477337371557951f, 0.0046651787124574184f, 0.003770488779991865f, 0.0029497870709747076f, 0.0018908517668023705f, 0.005035110749304295f, 0.0041476101614534855f, 0.001607927493751049f, 0.004650823771953583f, 0.004973673727363348f, 0.0029856874607503414f, 0.0035411438439041376f, 0.0023642166052013636f, 0.001842039986513555f, 0.003078056965023279f, 0.004268594551831484f, 0.006064293906092644f, 0.0024557532742619514f, 0.004074034281075001f, 0.003761168336495757f, 0.0030416834633797407f, 0.003006967017427087f, 0.0035044485703110695f, 0.002649265108630061f);
static const ai_layer_format_type conv2d_203_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_215_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_215_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_215_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_215_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_215_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_215_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_215_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_215_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_215_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_215_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_215_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0011739347828552127f, 0.0011103003052994609f, 0.0011955033987760544f, 0.0014263796620070934f, 0.0009728723089210689f, 0.0010779360309243202f, 0.0019101984798908234f, 0.000994176953099668f, 0.0010007452219724655f, 0.002061752602458f, 0.0013608606532216072f, 0.0011621223529800773f, 0.0013536181068047881f, 0.0015053944662213326f, 0.0012515593552961946f, 0.0012191097484901547f, 0.0012067140778526664f, 0.001754493685439229f, 0.0013327925698831677f, 0.0011666581267490983f, 0.0014971488853916526f, 0.0014827328268438578f, 0.001617385889403522f, 0.0008339483174495399f, 0.0011804333189502358f, 0.0013283778680488467f, 0.0015398961259052157f, 0.0010864046635106206f, 0.0008826490375213325f, 0.000916352728381753f, 0.0014204882318153977f, 0.0009817027021199465f, 0.0009884992614388466f, 0.0008537721005268395f, 0.0009942969772964716f, 0.0008489656611345708f, 0.001155464444309473f, 0.0007746036280877888f, 0.0007271957583725452f, 0.0008769446285441518f, 0.001384860253892839f, 0.001219696132466197f, 0.001007684739306569f, 0.001137160579673946f, 0.0012389235198497772f, 0.0013527332339435816f, 0.0007867548847571015f, 0.0011162359733134508f, 0.001593957538716495f, 0.001272976747713983f, 0.000958440825343132f, 0.0008089736220426857f, 0.0011970784980803728f, 0.001261179568246007f, 0.0013442911440506577f, 0.0013333343667909503f, 0.0011799425119534135f, 0.0019880649633705616f, 0.0016209827736020088f, 0.001037981011904776f, 0.0014401100343093276f, 0.00173683010507375f, 0.0010222087148576975f, 0.001153093297034502f, 0.0015466305194422603f, 0.0009844517335295677f, 0.0011888588778674603f, 0.0014425283297896385f, 0.001105822273530066f, 0.0009528378141112626f, 0.0014617653796449304f, 0.0014208167558535933f, 0.0008627685601823032f, 0.0015406743623316288f, 0.0017107210587710142f, 0.0009699587244540453f, 0.00098193041048944f, 0.001331288367509842f, 0.0008196171256713569f, 0.001483445754274726f, 0.0015261898515745997f, 0.0010529342107474804f, 0.0010763236787170172f, 0.0011897070799022913f, 0.0012840721756219864f, 0.0012889697682112455f, 0.0011739270994439721f, 0.0009893417591229081f, 0.0009857835248112679f, 0.0017661842284724116f, 0.0011024128179997206f, 0.0017846903065219522f, 0.0008606690098531544f, 0.0010858132736757398f, 0.0010939991334453225f, 0.000976937240920961f, 0.000951017311308533f, 0.0010309001663699746f, 0.0014059400418773293f, 0.0014119654661044478f, 0.0011951191117987037f, 0.0007941067451611161f, 0.0009487453498877585f, 0.0009778296807780862f, 0.0012769540771842003f, 0.0013249125331640244f, 0.0009973037522286177f, 0.0016556060872972012f, 0.0007424182258546352f, 0.0015035998076200485f, 0.0006863231537863612f, 0.00140414631459862f, 0.001140533946454525f, 0.0009015772375278175f, 0.001363277668133378f, 0.0014374646125361323f, 0.0009760843240655959f, 0.001561461016535759f, 0.0014602895826101303f, 0.001054434571415186f, 0.0012331567704677582f, 0.001423354260623455f, 0.0008923099958337843f, 0.0017110835760831833f, 0.001446243841201067f, 0.0012683833483606577f, 0.0007422166527248919f, 0.0005782146472483873f);
static const ai_layer_format_type conv2d_215_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_205_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_205_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_205_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_205_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_205_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_205_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_205_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_205_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_205_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_205_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_205_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.001335636363364756f, 0.0019088489934802055f, 0.001687300275079906f, 0.0014392983866855502f, 0.0010097742779180408f, 0.0012559113092720509f, 0.0015514635015279055f, 0.0015048931818455458f, 0.001467592315748334f, 0.002638572594150901f, 0.001210775226354599f, 0.0017109982436522841f, 0.0019745142199099064f, 0.0011306495871394873f, 0.0018867342732846737f, 0.0014464650303125381f, 0.0015958426520228386f, 0.0006603326182812452f, 0.0009046381455846131f, 0.0015358913224190474f, 0.002089564921334386f, 0.002061528153717518f, 0.0013517068000510335f, 0.002002093940973282f, 0.0018211535643786192f, 0.001281588338315487f, 0.0009955173591151834f, 0.002644329098984599f, 0.0013601593673229218f, 0.0012012141523882747f, 0.0012552656698971987f, 0.0013187233125790954f, 0.0015847817994654179f, 0.0009002078440971673f, 0.0016252229688689113f, 0.0013297038385644555f, 0.0014658876461908221f, 0.001230591326020658f, 0.0013702649157494307f, 0.0009414967498742044f, 0.0010142093524336815f, 0.0013946230756118894f, 0.0010343996109440923f, 0.0016941368812695146f, 0.0009475185652263463f, 0.0015130179235711694f, 0.0015554557321593165f, 0.001119430991820991f, 0.001087866141460836f, 0.0017415252514183521f, 0.0013618437806144357f, 0.0011829278664663434f, 0.0010022764327004552f, 0.0013751087244600058f, 0.0013798346044495702f, 0.0011724202195182443f, 0.001074026571586728f, 0.0014804716920480132f, 0.0017194605898112059f, 0.0010107072303071618f, 0.0016735231038182974f, 0.0011902668047696352f, 0.001529538189060986f, 0.001553257810883224f, 0.001606881502084434f, 0.0014455649070441723f, 0.0022591727320104837f, 0.0011135244276374578f, 0.0012822013814002275f, 0.002139882417395711f, 0.002887847600504756f, 0.0012920235749334097f, 0.0011135529493913054f, 0.0013187665026634932f, 0.0010074421297758818f, 0.0012444559251889586f, 0.0012105401838198304f, 0.001715620281174779f, 0.0015926964115351439f, 0.00110500562004745f, 0.002007703762501478f, 0.0014224741607904434f, 0.0015613730065524578f, 0.0016768648056313396f, 0.0012746736174449325f, 0.0016325048636645079f, 0.0010132448514923453f, 0.001339763286523521f, 0.0015046189073473215f, 0.0015231325523927808f, 0.0012266270350664854f, 0.0020515790674835443f, 0.001377846929244697f, 0.0012795458314940333f, 0.0015557549195364118f, 0.0021593491546809673f, 0.0011562524596229196f, 0.002254196209833026f, 0.0010553618194535375f, 0.0007894783047959208f, 0.0017655659466981888f, 0.001662048976868391f, 0.0016901687486097217f, 0.0016281453426927328f, 0.001946364063769579f, 0.0014787937980145216f, 0.0018408889882266521f, 0.0019758439157158136f, 0.001946674776263535f, 0.0008384895627386868f, 0.0014625375624746084f, 0.0008836950873956084f, 0.001559778698720038f, 0.0009379936964251101f, 0.0010932867880910635f, 0.0011043990962207317f, 0.0014810238499194384f, 0.0013851430267095566f, 0.0014367479598149657f, 0.0018563633784651756f, 0.0010578582296147943f, 0.001590878702700138f, 0.0007626218139193952f, 0.0014701146865263581f, 0.0009763812413439155f, 0.0021460221614688635f, 0.0014752360293641686f, 0.000962637597694993f);
static const ai_layer_format_type conv2d_205_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_206_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_206_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_206_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_206_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_206_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_206_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_206_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_206_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_206_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_206_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_206_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0008082144195213914f, 0.0008262339397333562f, 0.0009124850621446967f, 0.002319187158718705f, 0.0034898221492767334f, 0.0013282031286507845f, 0.001899606199003756f, 0.0010739167919382453f, 0.0015558273298665881f, 0.001056430395692587f, 0.00229639676399529f, 0.0006376586388796568f, 0.00149935157969594f, 0.00347743253223598f, 0.0018933962564915419f, 0.0017054385971277952f, 0.0012054796097800136f, 0.0013905437663197517f, 0.001758524333126843f, 0.0012721524108201265f, 0.0024632420390844345f, 0.001437012106180191f, 0.0015070943627506495f, 0.002160454634577036f, 0.001542167505249381f, 0.0017496432410553098f, 0.002306594280526042f, 0.001446979702450335f, 0.0015690949512645602f, 0.0012581383343786001f, 0.0019809657242149115f, 0.00208317581564188f, 0.0032887004781514406f, 0.0011576026445254683f, 0.0009551429538987577f, 0.002384857041761279f, 0.002049303613603115f, 0.0011005090782418847f, 0.002577099483460188f, 0.0018727921415120363f, 0.0012103565968573093f, 0.0009837794350460172f, 0.0008476894581690431f, 0.0009759466047398746f, 0.0007742817397229373f, 0.0013294587843120098f, 0.001903850818052888f, 0.0008551899227313697f, 0.0014902018010616302f, 0.0010658943792805076f, 0.0011776648461818695f, 0.0015570851974189281f, 0.0033024619333446026f, 0.0014832139713689685f, 0.0017085813451558352f, 0.00175301858689636f, 0.0011206925846636295f, 0.0014282920164987445f, 0.0016209798632189631f, 0.0006790332263335586f, 0.0019360821461305022f, 0.001204017666168511f, 0.001049982151016593f, 0.001000534393824637f, 0.0017737152520567179f, 0.0014599518617615104f, 0.0009711636230349541f, 0.002478214679285884f, 0.0013050995767116547f, 0.0011028993176296353f, 0.0010541160590946674f, 0.003331416752189398f, 0.0018639173358678818f, 0.0028861411847174168f, 0.0016026620287448168f, 0.0011155579704791307f, 0.003040495328605175f, 0.0007284159655682743f, 0.0008768748957663774f, 0.0015404113801196218f, 0.0018070408841595054f, 0.0022394885309040546f, 0.0015831736382097006f, 0.0011406114790588617f, 0.0009366702288389206f, 0.0031092993449419737f, 0.0010216367663815618f, 0.0011183996684849262f, 0.0006267345161177218f, 0.0011347414692863822f, 0.001527265296317637f, 0.0014276880538091063f, 0.002962761325761676f, 0.0015419014962390065f, 0.0017430192092433572f, 0.0009215088211931288f, 0.001882733078673482f, 0.0008741723140701652f, 0.001913794199936092f, 0.001437040395103395f, 0.0009680252405814826f, 0.0008710136753506958f, 0.0027756805066019297f, 0.0017941899131983519f, 0.0015614869771525264f, 0.0020710753742605448f, 0.004466656595468521f, 0.0013165625277906656f, 0.0015515597769990563f, 0.003300141543149948f, 0.0011770895216614008f, 0.0009792904602363706f, 0.0041994196362793446f, 0.001636412926018238f, 0.001412880257703364f, 0.0017480605747550726f, 0.0008814142784103751f, 0.0022026284132152796f, 0.002028675749897957f, 0.002482469193637371f, 0.0012903566239401698f, 0.0009723702678456903f, 0.0008648125221952796f, 0.0012418072437867522f, 0.0008413468603976071f, 0.0016067908145487309f, 0.0021532317623496056f, 0.0018193925498053432f);
static const ai_layer_format_type conv2d_206_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_207_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_207_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_207_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_207_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_207_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_207_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_207_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_207_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_207_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_207_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_207_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_207_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_207_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.012494613416492939f, 0.04184452071785927f, 0.017882253974676132f, 0.003747916081920266f, 0.006499112583696842f, 0.006360445637255907f, 0.004249800927937031f, 0.00964016281068325f, 0.006915915757417679f, 0.015396182425320148f, 0.004587541334331036f, 0.01500664185732603f, 0.004455098882317543f, 0.004103211686015129f, 0.008515765890479088f, 0.008468350395560265f, 0.010372727178037167f, 0.012038631364703178f, 0.008215312846004963f, 0.014067612588405609f, 0.01089391764253378f, 0.0047724186442792416f, 0.007797529920935631f, 0.004562561400234699f, 0.006079890299588442f, 0.00908088218420744f, 0.006475736852735281f, 0.004913145676255226f, 0.00836481899023056f, 0.010520958341658115f, 0.010974731296300888f, 0.004115200601518154f, 0.003213044721633196f, 0.014151982963085175f, 0.012683969922363758f, 0.0029955364298075438f, 0.005930703599005938f, 0.010820051655173302f, 0.006893801037222147f, 0.011760399676859379f, 0.012491411529481411f, 0.0142320292070508f, 0.006709822453558445f, 0.010924587026238441f, 0.011512958444654942f, 0.007648797240108252f, 0.010137866251170635f, 0.009585361927747726f, 0.004730571527034044f, 0.013010467402637005f, 0.0039591421373188496f, 0.016161678358912468f, 0.0037877382710576057f, 0.007294837851077318f, 0.0077727800235152245f, 0.006838872563093901f, 0.017334410920739174f, 0.007648811675608158f, 0.007356270682066679f, 0.016521211713552475f, 0.005052642431110144f, 0.003913773689419031f, 0.01735563948750496f, 0.009951548650860786f, 0.005910945124924183f, 0.005407753866165876f, 0.00873748492449522f, 0.00717565743252635f, 0.009078577160835266f, 0.013033547438681126f, 0.010643118061125278f, 0.0028609149158000946f, 0.005174731370061636f, 0.006110842805355787f, 0.008501970209181309f, 0.0093391053378582f, 0.007183619774878025f, 0.03124162368476391f, 0.02379247359931469f, 0.010140243917703629f, 0.004257562570273876f, 0.005569447297602892f, 0.008935618214309216f, 0.005538466386497021f, 0.008825037628412247f, 0.007806386332958937f, 0.01010563038289547f, 0.009090563282370567f, 0.014783600345253944f, 0.004291166551411152f, 0.0051429057493805885f, 0.012531130574643612f, 0.007221710402518511f, 0.005350752733647823f, 0.008698818273842335f, 0.011568293906748295f, 0.008392665535211563f, 0.009507184848189354f, 0.008721877820789814f, 0.005857463926076889f, 0.011498255655169487f, 0.010953419841825962f, 0.004249695222824812f, 0.00893357302993536f, 0.011071271263062954f, 0.0055533950217068195f, 0.003672979073598981f, 0.011206635273993015f, 0.01422705315053463f, 0.007830179296433926f, 0.005702037364244461f, 0.013594821095466614f, 0.004119602032005787f, 0.00725066801533103f, 0.00682268850505352f, 0.007805253379046917f, 0.015896890312433243f, 0.007576674688607454f, 0.007028731517493725f, 0.0023577045649290085f, 0.010486556217074394f, 0.015443531796336174f, 0.023270396515727043f, 0.007230209186673164f, 0.0209190733730793f, 0.012531821615993977f, 0.005124531686306f, 0.011686800047755241f);
static const ai_u16 conv2d_207_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_207_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_208_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_208_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_208_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_208_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_208_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_208_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_208_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_208_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_208_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_208_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_208_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0023421768564730883f, 0.0021013699006289244f, 0.0029706996865570545f, 0.0021780168171972036f, 0.002971053123474121f, 0.002684535225853324f, 0.0022234898060560226f, 0.0023639476858079433f, 0.0032113788183778524f, 0.003201802261173725f, 0.0022524285595864058f, 0.0018450375646352768f, 0.003123597241938114f, 0.0031899360474199057f, 0.0030093153472989798f, 0.002329957438632846f, 0.0030235336162149906f, 0.002603730419650674f, 0.0032516117207705975f, 0.0026120834518224f, 0.0033574842382222414f, 0.0020949444733560085f, 0.0041147517040371895f, 0.0031652036122977734f, 0.0029630784410983324f, 0.003836932359263301f, 0.00408865325152874f, 0.0024899912532418966f, 0.0028159157373011112f, 0.002415994182229042f, 0.0026474492624402046f, 0.002545552793890238f, 0.003179794643074274f, 0.0027592929545789957f, 0.002238348824903369f, 0.002213303232565522f, 0.003450507065281272f, 0.0021288536954671144f, 0.0030107577331364155f, 0.0026520960964262486f, 0.0014158409321680665f, 0.0017565707676112652f, 0.0020211110822856426f, 0.0024806824512779713f, 0.002742124255746603f, 0.0018141331383958459f, 0.0025825127959251404f, 0.003150930628180504f, 0.002122092293575406f, 0.002634344855323434f, 0.0025555745232850313f, 0.003296121023595333f, 0.0024284019600600004f, 0.0021817837841808796f, 0.0027377635706216097f, 0.0028652683831751347f, 0.002254452556371689f, 0.0025583787355571985f, 0.002595222555100918f, 0.0032276685815304518f, 0.0020657111890614033f, 0.002901781816035509f, 0.0033794636838138103f, 0.0021809006575495005f, 0.0022113206796348095f, 0.0017774770967662334f, 0.0030229089315980673f, 0.002882807282730937f, 0.0023358166217803955f, 0.003187407273799181f, 0.0026316833682358265f, 0.0023740010801702738f, 0.002180987037718296f, 0.003143307287245989f, 0.00293615716509521f, 0.0024740209337323904f, 0.0022616107016801834f, 0.003439247375354171f, 0.0028013880364596844f, 0.00256653712131083f, 0.0032509223092347383f, 0.0032543535344302654f, 0.0025875288993120193f, 0.0025292006321251392f, 0.0020252163521945477f, 0.0024407722521573305f, 0.002648141933605075f, 0.0025603363756090403f, 0.0018706446280702949f, 0.002856320235878229f, 0.0022850944660604f, 0.002848185831680894f, 0.002460242947563529f, 0.003022435586899519f, 0.002844139700755477f, 0.0029209705535322428f, 0.0025537158362567425f, 0.0017093544593080878f, 0.0028722784481942654f, 0.0024672765284776688f, 0.0030630258843302727f, 0.0030089698266237974f, 0.003269178792834282f, 0.002614686731249094f, 0.003593728644773364f, 0.0023370084818452597f, 0.0029907848220318556f, 0.0024197944439947605f, 0.004031115211546421f, 0.00200597639195621f, 0.0028263255953788757f, 0.0020657710265368223f, 0.0029914756305515766f, 0.0025388491339981556f, 0.0024202209897339344f, 0.0028569339774549007f, 0.004933402873575687f, 0.0029667536728084087f, 0.002568956930190325f, 0.0026028265710920095f, 0.003372837556526065f, 0.002281390829011798f, 0.0032719899900257587f, 0.0036678260657936335f, 0.002235841006040573f, 0.0022048414684832096f, 0.0023810036946088076f, 0.0027999512385576963f);
static const ai_layer_format_type conv2d_208_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_209_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_209_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_209_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_209_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_209_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_209_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_209_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_209_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_209_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_209_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_209_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0014668816002085805f, 0.0021487625781446695f, 0.002637465251609683f, 0.0024013991933315992f, 0.0024553185794502497f, 0.0010835165157914162f, 0.0025207488797605038f, 0.0017121781129390001f, 0.00106445059645921f, 0.001879552728496492f, 0.0052953665144741535f, 0.001782204955816269f, 0.0020986953750252724f, 0.0024909386411309242f, 0.0018655159510672092f, 0.002055136254057288f, 0.0005571708315983415f, 0.00266102678142488f, 0.001272417837753892f, 0.003655069973319769f, 0.0021166095975786448f, 0.0025986689142882824f, 0.0018375113140791655f, 0.0009427980985492468f, 0.0010579625377431512f, 0.0015274399193003774f, 0.0016857836162671447f, 0.001525680534541607f, 0.002708934713155031f, 0.0012622697977349162f, 0.0015179893234744668f, 0.001951589249074459f, 0.0018163626082241535f, 0.0022188290022313595f, 0.0020844575483351946f, 0.0015381459379568696f, 0.0018890333594754338f, 0.0015974221751093864f, 0.0021830382756888866f, 0.0015618528705090284f, 0.0029028886929154396f, 0.0019971730653196573f, 0.0026130361948162317f, 0.000976058654487133f, 0.0014154103118926287f, 0.0033377581275999546f, 0.003438231535255909f, 0.0019527445547282696f, 0.002780721988528967f, 0.0018079876899719238f, 0.0012640547938644886f, 0.0052414569072425365f, 0.001900809584185481f, 0.0024384416174143553f, 0.0018626705277711153f, 0.004153442569077015f, 0.0009430147474631667f, 0.002150951884686947f, 0.002038890728726983f, 0.0014725994551554322f, 0.0018615246517583728f, 0.0018212796421721578f, 0.0017429889412596822f, 0.0036758508067578077f, 0.0017695726128295064f, 0.0012798580573871732f, 0.0022807300556451082f, 0.0032579065300524235f, 0.001508259680122137f, 0.0011902739061042666f, 0.0021452910732477903f, 0.0017390918219462037f, 0.001617536530829966f, 0.0007680883281864226f, 0.0010597966611385345f, 0.0021646898239851f, 0.001135620754212141f, 0.002894071163609624f, 0.0018756798235699534f, 0.0017719535389915109f, 0.0011329983826726675f, 0.0010881045600399375f, 0.002169564599171281f, 0.002923507010564208f, 0.0006850819918327034f, 0.0011411195155233145f, 0.0010681101121008396f, 0.0007265926105901599f, 0.0021414789371192455f, 0.001202204148285091f, 0.0032258140854537487f, 0.0016006766818463802f, 0.0020124881993979216f, 0.002956066746264696f, 0.0009048940846696496f, 0.0011808756971731782f, 0.0012406405294314027f, 0.004343933891505003f, 0.0012650331482291222f, 0.0025750049389898777f, 0.0011633913964033127f, 0.002002781955525279f, 0.002930921269580722f, 0.0019065256929025054f, 0.0019487616373226047f, 0.002392401220276952f, 0.0011230639647692442f, 0.001143886474892497f, 0.002894152421504259f, 0.002510895486921072f, 0.0014120024861767888f, 0.0013116258196532726f, 0.002286691917106509f, 0.002158310730010271f, 0.0014417687198147178f, 0.001734473160468042f, 0.0024504673201590776f, 0.0033985332120209932f, 0.0032678055576980114f, 0.0028698837850242853f, 0.0015555210411548615f, 0.001391578116454184f, 0.000980965094640851f, 0.0018353946506977081f, 0.0014562292490154505f, 0.0020766903180629015f, 0.001589079387485981f, 0.0021876227110624313f);
static const ai_layer_format_type conv2d_209_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_210_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_210_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_210_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_210_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_210_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_210_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_210_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_210_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_210_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_210_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_210_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_210_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_210_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.011124367825686932f, 0.006127111613750458f, 0.007785776164382696f, 0.006609060801565647f, 0.008958714082837105f, 0.022282740101218224f, 0.00498959282413125f, 0.010182538069784641f, 0.007259292062371969f, 0.004422393627464771f, 0.0023822402581572533f, 0.006210725288838148f, 0.008798402734100819f, 0.0033468494657427073f, 0.0066306814551353455f, 0.0054189483635127544f, 0.02024117112159729f, 0.006977296434342861f, 0.012201840989291668f, 0.004704010672867298f, 0.00791846215724945f, 0.009525244124233723f, 0.01037456002086401f, 0.011621452867984772f, 0.00744199100881815f, 0.00869052391499281f, 0.010820899158716202f, 0.004688160959631205f, 0.0038027765695005655f, 0.008698347955942154f, 0.008339212276041508f, 0.009104576893150806f, 0.006456442177295685f, 0.007588683627545834f, 0.016694311052560806f, 0.004684395156800747f, 0.008681475184857845f, 0.014389515854418278f, 0.0044564371928572655f, 0.009514988400042057f, 0.0049834842793643475f, 0.011566889472305775f, 0.007398428861051798f, 0.008755029179155827f, 0.012434694916009903f, 0.005891060922294855f, 0.003406392177566886f, 0.0050441366620361805f, 0.004994967021048069f, 0.005418036598712206f, 0.00651785871013999f, 0.0044585224241018295f, 0.009465698152780533f, 0.005933393258601427f, 0.003828020766377449f, 0.004833533428609371f, 0.00951134879142046f, 0.003491375595331192f, 0.007618753705173731f, 0.00686271907761693f, 0.009924965910613537f, 0.004837130196392536f, 0.009800615720450878f, 0.005848506465554237f, 0.00597210880368948f, 0.007736179977655411f, 0.008299116976559162f, 0.00638947170227766f, 0.013399590738117695f, 0.007410751655697823f, 0.0049294596537947655f, 0.01755157858133316f, 0.014706941321492195f, 0.007532062008976936f, 0.014206629246473312f, 0.007045929320156574f, 0.006753908004611731f, 0.003697736421599984f, 0.005957833491265774f, 0.00472487835213542f, 0.009367125108838081f, 0.012296758592128754f, 0.006016910541802645f, 0.004287636838853359f, 0.0065844436176121235f, 0.007998326793313026f, 0.005445481278002262f, 0.016807306557893753f, 0.008558864705264568f, 0.014835250563919544f, 0.00797025766223669f, 0.011582925915718079f, 0.014715461060404778f, 0.009731058031320572f, 0.0491204708814621f, 0.005757973529398441f, 0.0100377993658185f, 0.0030567923095077276f, 0.00570564903318882f, 0.0060828980058431625f, 0.009511175565421581f, 0.005687791388481855f, 0.00606455048546195f, 0.011077734641730785f, 0.0068926578387618065f, 0.0058130500838160515f, 0.013065019622445107f, 0.010189375840127468f, 0.003228320274502039f, 0.007618645206093788f, 0.0045322999358177185f, 0.011263160035014153f, 0.008073601871728897f, 0.004133755806833506f, 0.011708652600646019f, 0.005795460660010576f, 0.010110455565154552f, 0.0049433219246566296f, 0.0032985175494104624f, 0.0029304788913577795f, 0.011792638339102268f, 0.013379189185798168f, 0.006731937173753977f, 0.0067555648274719715f, 0.005748315714299679f, 0.01080919150263071f, 0.008762810379266739f, 0.006101400591433048f);
static const ai_u16 conv2d_210_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_210_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_211_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_211_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_211_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_211_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_211_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_211_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_211_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_211_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_211_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_211_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_211_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0027641858905553818f, 0.0024698469787836075f, 0.003048627870157361f, 0.002508409321308136f, 0.0022059918846935034f, 0.00245539634488523f, 0.0023224439937621355f, 0.0023320948239415884f, 0.0023557250387966633f, 0.0026953215710818768f, 0.0020346452947705984f, 0.0025070307310670614f, 0.0024668790865689516f, 0.0017329572001472116f, 0.001834119320847094f, 0.0026807431131601334f, 0.0018591168336570263f, 0.002899257931858301f, 0.0021238289773464203f, 0.0021969249937683344f, 0.0024283085949718952f, 0.0024497308768332005f, 0.0025246222503483295f, 0.0020626613404601812f, 0.0029456813354045153f, 0.0027239446062594652f, 0.002448460552841425f, 0.002037197817116976f, 0.0023743135388940573f, 0.0021526890341192484f, 0.0028467639349400997f, 0.0018602401250973344f, 0.00299839093349874f, 0.002764234784990549f, 0.0032332853879779577f, 0.003372473642230034f, 0.0021026977337896824f, 0.0025518599431961775f, 0.0020751147530972958f, 0.0025260834954679012f, 0.0018829114269465208f, 0.0021592448465526104f, 0.002471677493304014f, 0.0021079175639897585f, 0.001385958050377667f, 0.0043666246347129345f, 0.0021388239692896605f, 0.002235839143395424f, 0.002334989607334137f, 0.0022466720547527075f, 0.0015913039678707719f, 0.002460349118337035f, 0.0022249016910791397f, 0.0027096723206341267f, 0.002190999686717987f, 0.002728154417127371f, 0.0019225154537707567f, 0.0026557566598057747f, 0.0031675000209361315f, 0.002578857121989131f, 0.002919514663517475f, 0.00200976082123816f, 0.002763679949566722f, 0.00278356927447021f, 0.0025234739296138287f, 0.002178563503548503f, 0.002490767976269126f, 0.002399848308414221f, 0.0025330730713903904f, 0.0029029175639152527f, 0.002529874676838517f, 0.0017925035208463669f, 0.0021600783802568913f, 0.0014912339393049479f, 0.002292115706950426f, 0.002604185603559017f, 0.002609364688396454f, 0.002693094778805971f, 0.0020282187033444643f, 0.001937340130098164f, 0.002509982790797949f, 0.002840369939804077f, 0.0020834747701883316f, 0.0020076888613402843f, 0.002140466123819351f, 0.001899923663586378f, 0.0026992452330887318f, 0.002286253497004509f, 0.0010544322431087494f, 0.003276893636211753f, 0.002119780285283923f, 0.0021685012616217136f, 0.003134131198748946f, 0.0024208102840930223f, 0.002586919814348221f, 0.00266311620362103f, 0.002872601617127657f, 0.002281345659866929f, 0.003630981780588627f, 0.0022842325270175934f, 0.001899892115034163f, 0.00266469968482852f, 0.0023695833515375853f, 0.003705444047227502f, 0.0022607462015002966f, 0.00344074540771544f, 0.0019797340501099825f, 0.0035721193999052048f, 0.0020346345845609903f, 0.0017157404217869043f, 0.0022979744244366884f, 0.0023952063638716936f, 0.0031453659757971764f, 0.0029224068857729435f, 0.003109855344519019f, 0.0020632499363273382f, 0.002500800881534815f, 0.0031880969181656837f, 0.0027035551611334085f, 0.0015844801673665643f, 0.00309915654361248f, 0.0027112870011478662f, 0.001604736316949129f, 0.002056560479104519f, 0.0020459736697375774f, 0.001918420777656138f, 0.0018336779903620481f, 0.002483417745679617f);
static const ai_layer_format_type conv2d_211_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_212_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_212_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_212_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_212_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_212_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_212_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_212_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_212_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_212_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_212_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_212_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0011332336580380797f, 0.0020068278536200523f, 0.003407089039683342f, 0.0021668276749551296f, 0.0021869242191314697f, 0.0017982878489419818f, 0.001124275615438819f, 0.0027256968896836042f, 0.0009757516672834754f, 0.0016109102871268988f, 0.004435231443494558f, 0.0020853409077972174f, 0.0011064052814617753f, 0.0010182408150285482f, 0.0013907653046771884f, 0.0022063779179006815f, 0.0036341126542538404f, 0.002565978793427348f, 0.0024820216931402683f, 0.0020092003978788853f, 0.0009980967734009027f, 0.00336848059669137f, 0.003562535857781768f, 0.0014649661025032401f, 0.0014507402665913105f, 0.0022254488430917263f, 0.0027684401720762253f, 0.0021346923895180225f, 0.0012962401378899813f, 0.0031493555288761854f, 0.002062809420749545f, 0.003222905332222581f, 0.003926509525626898f, 0.0030711893923580647f, 0.001271301880478859f, 0.0011124141747131944f, 0.002276834100484848f, 0.0024064392782747746f, 0.002736232941970229f, 0.0010256740497425199f, 0.002595159225165844f, 0.0021392053458839655f, 0.0012959488667547703f, 0.0011323592625558376f, 0.002197649097070098f, 0.0022351150400936604f, 0.0026583089493215084f, 0.004043084103614092f, 0.0018296127673238516f, 0.0021783753763884306f, 0.002355704316869378f, 0.0037986640818417072f, 0.0024734430480748415f, 0.0009472121600992978f, 0.0012104323832318187f, 0.0007169582531787455f, 0.003224479267373681f, 0.002995724556967616f, 0.003928215708583593f, 0.0011442340910434723f, 0.0010415776632726192f, 0.004123971797525883f, 0.0035506999120116234f, 0.0010967525886371732f, 0.0018608331447467208f, 0.0016343609895557165f, 0.001575975096784532f, 0.0012244503013789654f, 0.0012589652324095368f, 0.0016065064119175076f, 0.002671354217454791f, 0.0010819054441526532f, 0.001907528843730688f, 0.0014944056747481227f, 0.0033518976997584105f, 0.0024911402724683285f, 0.006341610103845596f, 0.002739244606345892f, 0.0024367766454815865f, 0.0028659862000495195f, 0.003498635720461607f, 0.003415709361433983f, 0.0034048568923026323f, 0.0013982976088300347f, 0.003353771986439824f, 0.0013866383815184236f, 0.002571705263108015f, 0.0016582078533247113f, 0.0022487053647637367f, 0.0019118092022836208f, 0.002448462415486574f, 0.0015008541522547603f, 0.003043578239157796f, 0.0013543731765821576f, 0.001044134027324617f, 0.001838519237935543f, 0.0020508135203272104f, 0.0017826700350269675f, 0.003945465665310621f, 0.0016709462506696582f, 0.003013600129634142f, 0.0016379306325688958f, 0.003289672778919339f, 0.0015594868455082178f, 0.002453116700053215f, 0.0025921938940882683f, 0.002125073689967394f, 0.0032466119155287743f, 0.003292696550488472f, 0.00202972162514925f, 0.0016487413085997105f, 0.001808286877349019f, 0.00253928080201149f, 0.0027041069697588682f, 0.002101233461871743f, 0.0017469155136495829f, 0.0008517950191162527f, 0.00339272478595376f, 0.0013289969647303224f, 0.0010930703720077872f, 0.0027145082131028175f, 0.0013260632986202836f, 0.0020147915929555893f, 0.0013927058316767216f, 0.002606486901640892f, 0.002491035731509328f, 0.0017648532520979643f, 0.0032826890237629414f);
static const ai_layer_format_type conv2d_212_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_213_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_213_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_213_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_213_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_213_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_213_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_213_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_213_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_213_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_213_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_213_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_213_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_213_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.01073863822966814f, 0.006409006658941507f, 0.0039786347188055515f, 0.00849562045186758f, 0.01019736286252737f, 0.010471636429429054f, 0.010286690667271614f, 0.004859637469053268f, 0.008057447150349617f, 0.01190008595585823f, 0.004779101349413395f, 0.004012966528534889f, 0.008558248169720173f, 0.009931633248925209f, 0.010419831611216068f, 0.009637145325541496f, 0.0057893418706953526f, 0.007125255186110735f, 0.005942425224930048f, 0.00586403114721179f, 0.006707942578941584f, 0.008014391176402569f, 0.004948477726429701f, 0.0047270432114601135f, 0.011698837392032146f, 0.006302358116954565f, 0.006831053178757429f, 0.004997116979211569f, 0.007319511380046606f, 0.006106072571128607f, 0.004993449430912733f, 0.006151332054287195f, 0.002265281742438674f, 0.0058193146251142025f, 0.006340415682643652f, 0.012898031622171402f, 0.003973656799644232f, 0.006649461574852467f, 0.00543719157576561f, 0.014377910643815994f, 0.007445014547556639f, 0.0046119350008666515f, 0.005499344319105148f, 0.010748411528766155f, 0.006476139184087515f, 0.00596964918076992f, 0.004090758040547371f, 0.003482464235275984f, 0.005729888565838337f, 0.009973378852009773f, 0.005992583464831114f, 0.0025239125825464725f, 0.007876130752265453f, 0.011884041130542755f, 0.007699758280068636f, 0.015004631131887436f, 0.007269034627825022f, 0.010868439450860023f, 0.004952918738126755f, 0.011461162939667702f, 0.008143658749759197f, 0.0027526929043233395f, 0.0038655768148601055f, 0.008144356310367584f, 0.006634277291595936f, 0.00721702491864562f, 0.0062846471555531025f, 0.011430555954575539f, 0.010242199525237083f, 0.00783928856253624f, 0.005459188483655453f, 0.0113082155585289f, 0.0057998644188046455f, 0.010378260165452957f, 0.005300675053149462f, 0.00544428825378418f, 0.004402032122015953f, 0.004973613191395998f, 0.006123354658484459f, 0.0032992984633892775f, 0.012733403593301773f, 0.0057846070267260075f, 0.0028751331847161055f, 0.008622481487691402f, 0.00438900338485837f, 0.006898084189742804f, 0.003691420191898942f, 0.005856961943209171f, 0.008931733667850494f, 0.006170200649648905f, 0.005015219561755657f, 0.01117359846830368f, 0.0022757877595722675f, 0.01011933945119381f, 0.012260140851140022f, 0.011783682741224766f, 0.00719500333070755f, 0.00951949693262577f, 0.0027629800606518984f, 0.01412040926516056f, 0.008546596392989159f, 0.005754250567406416f, 0.005434978753328323f, 0.012645012699067593f, 0.005846932530403137f, 0.010562323033809662f, 0.01215217262506485f, 0.004267240408807993f, 0.0054389177821576595f, 0.004903277847915888f, 0.01303332019597292f, 0.007571862079203129f, 0.00839882344007492f, 0.0048506190069019794f, 0.008190562948584557f, 0.00534231960773468f, 0.011577177792787552f, 0.0037190497387200594f, 0.008325050584971905f, 0.010447509586811066f, 0.004126257728785276f, 0.006195249501615763f, 0.00552909541875124f, 0.01077183522284031f, 0.009805039502680302f, 0.009508302435278893f, 0.008708738721907139f, 0.008690164424479008f);
static const ai_u16 conv2d_213_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_213_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_214_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_214_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_214_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_214_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_214_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_214_t_out_0_shape_ch_const_u16 = 128;
static const ai_i8 conv2d_214_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_214_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_214_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_214_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_214_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0030333634931594133f, 0.0026765090879052877f, 0.003045066259801388f, 0.001504037412814796f, 0.002142573706805706f, 0.0022142783273011446f, 0.0019612794276326895f, 0.0021979527082294226f, 0.0017040320672094822f, 0.003167667193338275f, 0.0023086087312549353f, 0.0020789192058146f, 0.002550167264416814f, 0.0023700690362602472f, 0.0018492526141926646f, 0.0029413814190775156f, 0.0034598601050674915f, 0.0021780459210276604f, 0.002033964963629842f, 0.0019868784584105015f, 0.00255219591781497f, 0.002478458220139146f, 0.002567692194133997f, 0.0017220542067661881f, 0.002093391725793481f, 0.0023347344249486923f, 0.0026007150299847126f, 0.0018384995637461543f, 0.0033947802148759365f, 0.0031032273545861244f, 0.0024240196216851473f, 0.0030010524205863476f, 0.0025467530358582735f, 0.0014499746030196548f, 0.00219148606993258f, 0.002404002007097006f, 0.002662509446963668f, 0.0027871744241565466f, 0.002727808663621545f, 0.002081979298964143f, 0.0043431296944618225f, 0.0038973207119852304f, 0.002709176391363144f, 0.0023312843404710293f, 0.0018457261612638831f, 0.004820707254111767f, 0.0022503468208014965f, 0.002997409785166383f, 0.0026085502468049526f, 0.002170156454667449f, 0.0017775259912014008f, 0.0020332324784249067f, 0.0023442574311047792f, 0.0019397928845137358f, 0.002612893469631672f, 0.0018720671068876982f, 0.0021790447644889355f, 0.0020944932475686073f, 0.0023612056393176317f, 0.0015832720091566443f, 0.0017797959735617042f, 0.0026226898189634085f, 0.0022179170046001673f, 0.0023891760502010584f, 0.0016812868416309357f, 0.0028703566640615463f, 0.0029476783238351345f, 0.0029078596271574497f, 0.001883442746475339f, 0.0018204760272055864f, 0.0016919849440455437f, 0.001964482944458723f, 0.002483281074091792f, 0.002108366461470723f, 0.0015931607922539115f, 0.0019731400534510612f, 0.0027020536363124847f, 0.0016342849703505635f, 0.0020468421280384064f, 0.005009176675230265f, 0.002125845057889819f, 0.0021761280950158834f, 0.0029164014849811792f, 0.0018212359864264727f, 0.0020522698760032654f, 0.0022143537644296885f, 0.002322064246982336f, 0.0028118325863033533f, 0.002233481500297785f, 0.00237008067779243f, 0.001703561400063336f, 0.003365290816873312f, 0.0026593338698148727f, 0.0029563107527792454f, 0.002416805597022176f, 0.002629173221066594f, 0.0025789113715291023f, 0.002467207843437791f, 0.0017872342141345143f, 0.0019069034606218338f, 0.0016607950674369931f, 0.002250485587865114f, 0.002233825856819749f, 0.0017316079465672374f, 0.002426485065370798f, 0.0029430328868329525f, 0.002095072064548731f, 0.002281910041347146f, 0.0026378468610346317f, 0.0019668075256049633f, 0.0036819525994360447f, 0.002693312708288431f, 0.0024583949707448483f, 0.0021549807861447334f, 0.001647556433454156f, 0.0024943880271166563f, 0.0021059943828731775f, 0.0019402443431317806f, 0.0015997372101992369f, 0.003192377043887973f, 0.002122990321367979f, 0.002191158477216959f, 0.0017932256450876594f, 0.0026617792900651693f, 0.0023616969119757414f, 0.0037068126257508993f, 0.002078566700220108f, 0.0014272015541791916f);
static const ai_layer_format_type conv2d_214_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u16 conv2d_217_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_217_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_217_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_217_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_217_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_217_t_out_0_shape_ch_const_u16 = 256;
static const ai_i8 conv2d_217_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_217_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_217_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_217_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_217_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0023653230164200068f, 0.0014537442475557327f, 0.0022193018812686205f, 0.0024380323011428118f, 0.0017025539418682456f, 0.0031258559320122004f, 0.0010492492001503706f, 0.0016891416162252426f, 0.0016904574586078525f, 0.0027226824313402176f, 0.0014766937820240855f, 0.0013384505873546004f, 0.0012649918207898736f, 0.001357796136289835f, 0.0009773354977369308f, 0.001480738166719675f, 0.0019284295849502087f, 0.0016320819268003106f, 0.0028860135935246944f, 0.002070782706141472f, 0.001654758001677692f, 0.0012723696418106556f, 0.0018292322056367993f, 0.0021136559080332518f, 0.0018941691378131509f, 0.0017876316560432315f, 0.001968763768672943f, 0.001159587176516652f, 0.001819994649849832f, 0.0015525358030572534f, 0.002164524747058749f, 0.0036088204942643642f, 0.001424867776222527f, 0.0024719913490116596f, 0.0024425508454442024f, 0.001879995921626687f, 0.00228423741646111f, 0.0017574358498677611f, 0.0020897018257528543f, 0.0016875717556104064f, 0.0016152799362316728f, 0.001952388440258801f, 0.001821981742978096f, 0.0014904640847817063f, 0.001233027782291174f, 0.001816443633288145f, 0.0015260549262166023f, 0.0015480598667636514f, 0.0025397988501936197f, 0.0012402102584019303f, 0.0015464166644960642f, 0.002321431180462241f, 0.0018440182320773602f, 0.001759217120707035f, 0.00283731147646904f, 0.0014210690278559923f, 0.0019534872844815254f, 0.0012680741492658854f, 0.0014209538931027055f, 0.001502790255472064f, 0.001876675640232861f, 0.0018284133402630687f, 0.0013569893781095743f, 0.001739713130518794f, 0.0016129822470247746f, 0.0015281933592632413f, 0.0009750996250659227f, 0.0021163644269108772f, 0.002001339802518487f, 0.0014828669372946024f, 0.0013924798695370555f, 0.0013617551885545254f, 0.0018643439980223775f, 0.0021256504114717245f, 0.002131309825927019f, 0.004469853360205889f, 0.0019951225258409977f, 0.0015462948940694332f, 0.002917410107329488f, 0.0023613350931555033f, 0.0020253851544111967f, 0.0017396192997694016f, 0.0018061171285808086f, 0.0016639952082186937f, 0.001458558370359242f, 0.002301170025020838f, 0.0017712798435240984f, 0.0024521087761968374f, 0.001547584543004632f, 0.002231147140264511f, 0.00216274568811059f, 0.001626266515813768f, 0.001985239563509822f, 0.001408207812346518f, 0.0012846441240981221f, 0.0018010743660852313f, 0.001819371129386127f, 0.001873636618256569f, 0.0013411828549578786f, 0.0016088122501969337f, 0.001771261217072606f, 0.001917138695716858f, 0.00175381766166538f, 0.0018272990128025413f, 0.0017259124433621764f, 0.0014666959177702665f, 0.002392648719251156f, 0.0016675979131832719f, 0.0019272536737844348f, 0.0019162633689120412f, 0.0018092493992298841f, 0.0010804592166095972f, 0.0020104991272091866f, 0.0025729751214385033f, 0.0020296997390687466f, 0.0017119193216785789f, 0.002489131409674883f, 0.0014800481731072068f, 0.0012997053563594818f, 0.0016988088609650731f, 0.001932838698849082f, 0.0017828134587034583f, 0.0020332501735538244f, 0.0016886916710063815f, 0.0023964184802025557f, 0.0022741553839296103f, 0.0019701772835105658f, 0.0018187985988333821f, 0.0014297205489128828f, 0.002334224758669734f, 0.0017547588795423508f, 0.0016389371594414115f, 0.0013780345907434821f, 0.001413776190020144f, 0.001918389811180532f, 0.0021640053018927574f, 0.0014286047080531716f, 0.0015494137769564986f, 0.0017576556419953704f, 0.0033995008561760187f, 0.002748614875599742f, 0.0019767493940889835f, 0.0019403558690100908f, 0.0020038315560668707f, 0.002448124112561345f, 0.0014635673724114895f, 0.002850777469575405f, 0.001493564574047923f, 0.0015328343724831939f, 0.0019522466463968158f, 0.0013339961878955364f, 0.002225731033831835f, 0.0025952078867703676f, 0.0017466337885707617f, 0.0011276437435299158f, 0.0014635996194556355f, 0.0018717829370871186f, 0.0017408655257895589f, 0.001652885926887393f, 0.0022058729082345963f, 0.0019540877547115088f, 0.0019297250546514988f, 0.0009979103924706578f, 0.0018016309477388859f, 0.0019571271259337664f, 0.002594902878627181f, 0.0018729959847405553f, 0.002469738945364952f, 0.0016260588308796287f, 0.0016400197055190802f, 0.0019836679566651583f, 0.0024483934976160526f, 0.001264214632101357f, 0.0013036224991083145f, 0.0012646258110180497f, 0.0019400485325604677f, 0.002541328314691782f, 0.00117450300604105f, 0.0026162408757954836f, 0.0018704601097851992f, 0.0036196615546941757f, 0.001463307999074459f, 0.0015169078251346946f, 0.0011507765157148242f, 0.0012129591777920723f, 0.001518457429483533f, 0.0018580072792246938f, 0.0014614452375099063f, 0.001707523362711072f, 0.0017646945780143142f, 0.001803635386750102f, 0.002088452922180295f, 0.0020905425772070885f, 0.00252887443639338f, 0.002044673077762127f, 0.001817058422602713f, 0.0016504112863913178f, 0.002505404409021139f, 0.0018435762031003833f, 0.0025306749157607555f, 0.0014341662172228098f, 0.0013114650500938296f, 0.0013208970194682479f, 0.001424222718924284f, 0.0015047653578221798f, 0.001685428200289607f, 0.0024071289226412773f, 0.0026823680382221937f, 0.0015814960934221745f, 0.0019830812234431505f, 0.0017631970113143325f, 0.001766604371368885f, 0.0022451458498835564f, 0.0020380723290145397f, 0.0016606475692242384f, 0.0013413564302027225f, 0.0015880442224442959f, 0.001949649304151535f, 0.0015748597215861082f, 0.0017192332306876779f, 0.0022012554109096527f, 0.001429280498996377f, 0.00143020274117589f, 0.0021016078535467386f, 0.0016602661926299334f, 0.0019167209975421429f, 0.0017063708510249853f, 0.0018890972714871168f, 0.0020206880290061235f, 0.0013826193753629923f, 0.0020705536007881165f, 0.0018204629886895418f, 0.0014626180054619908f, 0.0029810594860464334f, 0.0022581538651138544f, 0.002140368102118373f, 0.001457751146517694f, 0.001790821086615324f, 0.0025722691789269447f, 0.001539941062219441f, 0.0017332951538264751f, 0.002605830319225788f, 0.0017083880957216024f, 0.0016879546456038952f, 0.0021434405352920294f, 0.002446359721943736f, 0.0024489026982337236f, 0.001471833442337811f, 0.0016953102312982082f, 0.0018517961725592613f, 0.0016745147295296192f, 0.0014105731388553977f, 0.0022120214998722076f, 0.0015351840993389487f, 0.0017406189581379294f, 0.0028871623799204826f);
static const ai_layer_format_type conv2d_217_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_218_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_218_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_218_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_218_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_218_t_in_0_shape_ch_const_u16 = 256;
static const ai_u16 conv2d_218_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_218_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_218_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_218_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_218_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_218_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0009323226404376328f, 0.0008922040578909218f, 0.0007414556457661092f, 0.0008263540803454816f, 0.0010979598155245185f, 0.0027176011353731155f, 0.000884742068592459f, 0.0019215465290471911f, 0.0007738310378044844f, 0.0009192388388328254f, 0.0012108159717172384f, 0.0004429443215485662f, 0.0011721989139914513f, 0.000990378437563777f, 0.0008419100195169449f, 0.0005789090064354241f, 0.0017859773943200707f, 0.000575779820792377f, 0.0005769554409198463f, 0.0006922414759173989f, 0.0014199408469721675f, 0.0025005328934639692f, 0.0008123809820972383f, 0.0006836337852291763f, 0.0009456843254156411f, 0.0005717792082577944f, 0.0008381746592931449f, 0.0005984568851999938f, 0.0017145187593996525f, 0.0008064533467404544f, 0.000958675576839596f, 0.0004525227122940123f, 0.0015250868164002895f, 0.0004960939404554665f, 0.0004918099730275571f, 0.001146697555668652f, 0.000881206477060914f, 0.0007025762461125851f, 0.001304621109738946f, 0.0014275361318141222f, 0.0008993791416287422f, 0.0008914724458009005f, 0.0009597402531653643f, 0.0007593039772473276f, 0.0006674479227513075f, 0.0017247305950149894f, 0.0005415307241491973f, 0.0007685626042075455f, 0.0011941377306357026f, 0.0007283164886757731f, 0.001103130867704749f, 0.0006227202247828245f, 0.0007052388973534107f, 0.0005739404587075114f, 0.0008256995351985097f, 0.0015341470716521144f, 0.0009656455367803574f, 0.0012726695276796818f, 0.001181214116513729f, 0.0009169878903776407f, 0.002009814139455557f, 0.0005976308602839708f, 0.00043044742778874934f, 0.0007487437687814236f);
static const ai_layer_format_type conv2d_218_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_219_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_219_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_219_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_219_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_219_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_219_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_219_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_219_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_219_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_219_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_219_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_219_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_219_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.009028768166899681f, 0.006187844090163708f, 0.003369423095136881f, 0.014041370712220669f, 0.008143875747919083f, 0.0026563210412859917f, 0.008207199163734913f, 0.0016110677970573306f, 0.008566530421376228f, 0.006880102679133415f, 0.004572071600705385f, 0.010889041237533092f, 0.0036902721039950848f, 0.0022889149840921164f, 0.004390724468976259f, 0.007318946532905102f, 0.004409358836710453f, 0.009626814164221287f, 0.00428833719342947f, 0.005956757813692093f, 0.0031779096461832523f, 0.005527175031602383f, 0.004127358552068472f, 0.0054748025722801685f, 0.01022497471421957f, 0.010809427127242088f, 0.0029690645169466734f, 0.007681467570364475f, 0.005485257133841515f, 0.005669473670423031f, 0.00398688018321991f, 0.005507206544280052f, 0.005004300270229578f, 0.012162802740931511f, 0.006939346436411142f, 0.006812131963670254f, 0.005646231584250927f, 0.011660244315862656f, 0.006929476745426655f, 0.004918618127703667f, 0.008486902341246605f, 0.004538451787084341f, 0.006315988954156637f, 0.016391100361943245f, 0.015024096705019474f, 0.004757753573358059f, 0.006620224565267563f, 0.010824112221598625f, 0.006468960549682379f, 0.007275938987731934f, 0.0020705810748040676f, 0.007052348926663399f, 0.006463104393333197f, 0.010553970001637936f, 0.007677734363824129f, 0.0074831959791481495f, 0.007432080805301666f, 0.005342687945812941f, 0.003843416925519705f, 0.00891314260661602f, 0.004029399249702692f, 0.005032982211560011f, 0.00989426951855421f, 0.0031591167207807302f);
static const ai_u16 conv2d_219_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_219_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_220_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_220_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_220_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_220_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_220_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_220_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_220_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_220_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_220_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_220_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_220_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0024758686777204275f, 0.003768234746530652f, 0.0027553648687899113f, 0.0018797236261889338f, 0.003792654722929001f, 0.005264089908450842f, 0.003969559445977211f, 0.0040107849054038525f, 0.0029312463011592627f, 0.001109303324483335f, 0.005183693021535873f, 0.0016728207701817155f, 0.003167466726154089f, 0.004463279154151678f, 0.00393774313852191f, 0.00496702129021287f, 0.0028562822844833136f, 0.0037046358920633793f, 0.004715229384601116f, 0.0016984061803668737f, 0.005014060065150261f, 0.001583938137628138f, 0.0010645980946719646f, 0.005320400930941105f, 0.0010669993935152888f, 0.002500909613445401f, 0.001633089384995401f, 0.0014745760709047318f, 0.000445445126388222f, 0.0019622319377958775f, 0.0033880523405969143f, 0.0012557508889585733f, 0.0010638608364388347f, 0.0017373738810420036f, 0.001981697976589203f, 0.004283595364540815f, 0.002067209454253316f, 0.002474656328558922f, 0.003340688068419695f, 0.005115995649248362f, 0.002373842988163233f, 0.0011294328141957521f, 0.0022763421293348074f, 0.0024973247200250626f, 0.006426954176276922f, 0.004065340850502253f, 0.0028186652343720198f, 0.0015751473838463426f, 0.0051786527037620544f, 0.0007883185753598809f, 0.003141982015222311f, 0.004688027780503035f, 0.003884750884026289f, 0.006797190755605698f, 0.0031530270352959633f, 0.004219751339405775f, 0.0028481590561568737f, 0.004820818081498146f, 0.002977219643071294f, 0.0020098360255360603f, 0.002937980694696307f, 0.003534595249220729f, 0.003981425892561674f, 0.003316012676805258f);
static const ai_layer_format_type conv2d_220_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_221_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_221_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_221_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_221_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_221_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_221_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_221_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_221_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_221_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_221_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_221_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_221_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_221_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.007217698730528355f, 0.004415780771523714f, 0.005522237159311771f, 0.005590657703578472f, 0.007866241969168186f, 0.002538497792556882f, 0.0035250773653388023f, 0.0045247976668179035f, 0.004225149750709534f, 0.00781992357224226f, 0.005692198872566223f, 0.012551681138575077f, 0.0030986755155026913f, 0.004505116492509842f, 0.005091951694339514f, 0.005262632388621569f, 0.006628029514104128f, 0.0048830751329660416f, 0.0029648677445948124f, 0.006741738878190517f, 0.0051198964938521385f, 0.013574324548244476f, 0.019414160400629044f, 0.004673799499869347f, 0.004964625462889671f, 0.008008483797311783f, 0.007662850432097912f, 0.013997063972055912f, 0.012798628769814968f, 0.007085766643285751f, 0.0030667127575725317f, 0.00431143119931221f, 0.009730406105518341f, 0.004584806971251965f, 0.01027460303157568f, 0.0035394488368183374f, 0.0015155558940023184f, 0.003025730373337865f, 0.005692646373063326f, 0.0032654134556651115f, 0.009231138043105602f, 0.0229336004704237f, 0.0037970521952956915f, 0.0025658784434199333f, 0.0021003116853535175f, 0.005080096423625946f, 0.003942880313843489f, 0.006766503676772118f, 0.005723129957914352f, 0.013955419883131981f, 0.005196640733629465f, 0.0036107227206230164f, 0.006896155420690775f, 0.0022551219444721937f, 0.004354548640549183f, 0.005600455682724714f, 0.006423989776521921f, 0.0025689739268273115f, 0.004249020013958216f, 0.004149848595261574f, 0.0018714888719841838f, 0.008000279776751995f, 0.003259825985878706f, 0.004424830432981253f);
static const ai_u16 conv2d_221_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_221_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_222_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_222_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_222_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_222_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_222_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_222_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_222_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_222_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_222_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_222_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_222_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0017415019683539867f, 0.0023299541790038347f, 0.001480531762354076f, 0.0009129954851232469f, 0.0012289376463741064f, 0.001671580015681684f, 0.0009009233326651156f, 0.0017007256392389536f, 0.0020743932109326124f, 0.003486046101897955f, 0.0022052780259400606f, 0.0010816804133355618f, 0.0033850057516247034f, 0.000720110721886158f, 0.0024456956889480352f, 0.0019959888886660337f, 0.0014323678333312273f, 0.0008095681550912559f, 0.00329361530020833f, 0.002072724513709545f, 0.0008810160215944052f, 0.002863825298845768f, 0.002588595263659954f, 0.0011909524910151958f, 0.0005855959607288241f, 0.0007527723209932446f, 0.002996459137648344f, 0.0018806575099006295f, 0.001964334398508072f, 0.0015987646766006947f, 0.0013424071948975325f, 0.002810924779623747f, 0.00038136864895932376f, 0.0010994169861078262f, 0.0020964685827493668f, 0.0008736646850593388f, 0.0009242757805623114f, 0.0020671533420681953f, 0.0021535472478717566f, 0.0013418650487437844f, 0.0013832473196089268f, 0.00041726804920472205f, 0.001030952436849475f, 0.0006678972276858985f, 0.0024851826019585133f, 0.0017781521892175078f, 0.0005169106880202889f, 0.001668445998802781f, 0.0013873721472918987f, 0.0018748141592368484f, 0.0021658672485500574f, 0.0014817197807133198f, 0.0009308158769272268f, 0.0010582518298178911f, 0.0020657090935856104f, 0.0014144167071208358f, 0.001089658122509718f, 0.0012248535640537739f, 0.0006419230485334992f, 0.0011074444046244025f, 0.0024171839468181133f, 0.0014922635164111853f, 0.0015804918948560953f, 0.0018504403997212648f);
static const ai_layer_format_type conv2d_222_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_223_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_223_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_223_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_223_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_223_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_223_t_out_0_shape_ch_const_u16 = 3;
static const ai_i8 conv2d_223_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_223_t_out_0_fmt_zero_const_s8 = 65;
static const ai_float conv2d_223_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_223_t_out_0_fmt_scale_const_f32 = 0.12583895027637482f;
static const ai_float conv2d_223_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004580453969538212f, 0.009992550127208233f, 0.0023488264996558428f);
static const ai_layer_format_type conv2d_223_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_224_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_224_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_224_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_224_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_224_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_224_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_224_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_224_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_224_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_224_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_224_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_224_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_224_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.006536990869790316f, 0.0065201385878026485f, 0.005992229096591473f, 0.00889834389090538f, 0.0025146345142275095f, 0.006686838809400797f, 0.006055712234228849f, 0.002813811181113124f, 0.003194964723661542f, 0.0038489201106131077f, 0.006505942903459072f, 0.006473701912909746f, 0.005118953064084053f, 0.002603285014629364f, 0.003304859157651663f, 0.012696626596152782f, 0.007273421622812748f, 0.01456589438021183f, 0.00885054748505354f, 0.00542358448728919f, 0.005116410553455353f, 0.002576416125521064f, 0.003884735982865095f, 0.005931281950324774f, 0.004580871667712927f, 0.004386077169328928f, 0.0150947580114007f, 0.004643472842872143f, 0.007155558560043573f, 0.006046615075320005f, 0.008090685121715069f, 0.01317165419459343f, 0.004126027692109346f, 0.007679183967411518f, 0.011520013213157654f, 0.009934340603649616f, 0.008273320272564888f, 0.008526871912181377f, 0.005120410583913326f, 0.007035575807094574f, 0.005533040966838598f, 0.004235174041241407f, 0.007902385666966438f, 0.010001451708376408f, 0.010796595364809036f, 0.0030133165419101715f, 0.010642053559422493f, 0.0034972415305674076f, 0.004167044535279274f, 0.010731191374361515f, 0.008760343305766582f, 0.007594403810799122f, 0.010910908691585064f, 0.014973687939345837f, 0.007072311360388994f, 0.003282577730715275f, 0.00406168308109045f, 0.004711107350885868f, 0.009330661036074162f, 0.014768964610993862f, 0.0024470752105116844f, 0.005368716549128294f, 0.015387105755507946f, 0.007435378152877092f);
static const ai_u16 conv2d_224_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_224_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_225_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_225_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_225_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_225_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_225_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_225_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_225_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_225_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_225_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_225_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_225_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003035374917089939f, 0.0030738457571715117f, 0.0016532373847439885f, 0.003099356312304735f, 0.001453423174098134f, 0.00334754167124629f, 0.0028623798862099648f, 0.0029615811072289944f, 0.0024761802051216364f, 0.002429259242489934f, 0.00141426722984761f, 0.002857377054169774f, 0.004852680955082178f, 0.002689291024580598f, 0.0025074747391045094f, 0.004273585509508848f, 0.0023541662376374006f, 0.005289386957883835f, 0.0010260981507599354f, 0.004422668367624283f, 0.0009519394370727241f, 0.003266366897150874f, 0.0026055139023810625f, 0.0036623168271034956f, 0.0032458894420415163f, 0.0025903901550918818f, 0.005150016862899065f, 0.002048238879069686f, 0.003324986668303609f, 0.0009062526514753699f, 0.0017634239047765732f, 0.002571908989921212f, 0.0019470314728096128f, 0.0009439575951546431f, 0.0020960005931556225f, 0.0026540711987763643f, 0.0023304123897105455f, 0.002995912218466401f, 0.0025538953486829996f, 0.0031780365388840437f, 0.002072998322546482f, 0.0013840765459463f, 0.0009678049827925861f, 0.0009882230078801513f, 0.0013095225440338254f, 0.004867976997047663f, 0.0013214927166700363f, 0.0022653418127447367f, 0.0025553121231496334f, 0.0016519383061677217f, 0.006027701310813427f, 0.0037880439776927233f, 0.0010681233834475279f, 0.0021656532771885395f, 0.0024006699677556753f, 0.004465916659682989f, 0.004423236474394798f, 0.0039130449295043945f, 0.004231317900121212f, 0.00315413367934525f, 0.0026399188209325075f, 0.0019987844862043858f, 0.0024868182372301817f, 0.003351048333570361f);
static const ai_layer_format_type conv2d_225_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_226_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_226_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_226_pad_before_t_in_0_shape_h_const_u32 = 15;

static const ai_u16 conv2d_226_t_in_0_shape_w_const_u16 = 17;
static const ai_u16 conv2d_226_t_in_0_shape_h_const_u16 = 17;
static const ai_u16 conv2d_226_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_226_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_226_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_226_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_226_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_226_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_226_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_226_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005812093149870634f, 0.0038335416465997696f, 0.00840094592422247f, 0.004240852314978838f, 0.005469680298119783f, 0.006074007134884596f, 0.0024258445482701063f, 0.004326373804360628f, 0.00553788710385561f, 0.003748272778466344f, 0.008131335489451885f, 0.002942402148619294f, 0.007668583653867245f, 0.005350095219910145f, 0.009013798087835312f, 0.0036663957871496677f, 0.004833754152059555f, 0.0015367752639576793f, 0.007243952248245478f, 0.004325315821915865f, 0.00823475793004036f, 0.005191574338823557f, 0.003830311819911003f, 0.004340700805187225f, 0.0027154413983225822f, 0.005186012946069241f, 0.002993522211909294f, 0.003185512963682413f, 0.0029836047906428576f, 0.021695051342248917f, 0.005963641218841076f, 0.004336617421358824f, 0.004323112312704325f, 0.009050109423696995f, 0.01781715825200081f, 0.0036602397449314594f, 0.0033254462759941816f, 0.0048436750657856464f, 0.004954578820616007f, 0.003939264919608831f, 0.003820949699729681f, 0.011276266537606716f, 0.007525592111051083f, 0.013733761385083199f, 0.010921592824161053f, 0.002339831553399563f, 0.005394641775637865f, 0.005902584176510572f, 0.00629592826589942f, 0.007147431839257479f, 0.0028252454940229654f, 0.002967278938740492f, 0.01227226946502924f, 0.005416614469140768f, 0.015613978728652f, 0.011451700702309608f, 0.005251492373645306f, 0.004401441663503647f, 0.003028698032721877f, 0.0028546734247356653f, 0.010813096538186073f, 0.006211553234606981f, 0.006661950144916773f, 0.002425977261736989f);
static const ai_u16 conv2d_226_t_out_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_226_t_out_0_shape_h_const_u16 = 15;

static const ai_u16 conv2d_227_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_227_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_227_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_227_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_227_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_227_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_227_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_227_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_227_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_227_t_out_0_fmt_scale_const_f32 = 0.018259815871715546f;
static const ai_float conv2d_227_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0009399120463058352f, 0.0014949656324461102f, 0.0010304789757356048f, 0.000698647927492857f, 0.0018231633584946394f, 0.0008799751522019506f, 0.000795337138697505f, 0.0014055881183594465f, 0.000775793450884521f, 0.0013283293228596449f, 0.001084964838810265f, 0.0018022909061983228f, 0.0005042041884735227f, 0.0006895707920193672f, 0.0008497550152242184f, 0.001102300127968192f, 0.0023140544071793556f, 0.0010347557254135609f, 0.0011230915552005172f, 0.0006855341489426792f, 0.0005198934231884778f, 0.0009609890985302627f, 0.0007452340214513242f, 0.001038666465319693f, 0.0010378985898569226f, 0.0008229836821556091f, 0.0014386021066457033f, 0.0006648796843364835f, 0.0015426753088831902f, 0.003082982962951064f, 0.002675828291103244f, 0.0009903744794428349f, 0.0016551876906305552f, 0.001523687387816608f, 0.001344439573585987f, 0.0005638596485368907f, 0.0007859486504457891f, 0.0013184595154598355f, 0.0013395288260653615f, 0.0008161274017766118f, 0.0015412713401019573f, 0.0011607769411057234f, 0.0012153603602200747f, 0.0006988085224293172f, 0.0027256037574261427f, 0.00168656837195158f, 0.0011133329244330525f, 0.0011408519931137562f, 0.001137715415097773f, 0.0006217532209120691f, 0.0007525286637246609f, 0.003747624112293124f, 0.002121663885191083f, 0.0013014915166422725f, 0.0015797455562278628f, 0.0008619926520623267f, 0.0009635695023462176f, 0.0010923302033916116f, 0.0017331386916339397f, 0.0012388851027935743f, 0.0004484383971430361f, 0.0006447446648962796f, 0.0014075065264478326f, 0.0007228568429127336f);
static const ai_layer_format_type conv2d_227_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_229_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_229_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_229_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_229_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_229_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_229_t_out_0_shape_ch_const_u16 = 12;
static const ai_i8 conv2d_229_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_229_t_out_0_fmt_zero_const_s8 = 65;
static const ai_float conv2d_229_t_in_0_fmt_scale_const_f32 = 0.018259815871715546f;
static const ai_float conv2d_229_t_out_0_fmt_scale_const_f32 = 0.12583895027637482f;
static const ai_float conv2d_229_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.010968227870762348f, 0.013437706045806408f, 0.005579811055213213f, 0.007770853117108345f, 0.050435762852430344f, 0.002150952350348234f, 0.014301951974630356f, 0.010663389228284359f, 0.00470471428707242f, 0.005262988153845072f, 0.030054107308387756f, 0.002175908302888274f);
static const ai_layer_format_type conv2d_229_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_228_t_in_0_shape_w_const_u16 = 15;
static const ai_u16 conv2d_228_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_228_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_228_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_228_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_228_t_out_0_shape_ch_const_u16 = 3;
static const ai_i8 conv2d_228_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_228_t_out_0_fmt_zero_const_s8 = 65;
static const ai_float conv2d_228_t_in_0_fmt_scale_const_f32 = 0.018259815871715546f;
static const ai_float conv2d_228_t_out_0_fmt_scale_const_f32 = 0.12583895027637482f;
static const ai_float conv2d_228_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.03554869443178177f, 0.013303413987159729f, 0.003111042082309723f);
static const ai_layer_format_type conv2d_228_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u32 conversion_231_t_out_0_shape_h_w_ch_d_prod_const_u32 = 4050;
static const ai_float conversion_231_t_in_0_fmt_scale_const_f32 = 0.12583895027637482f;
static const ai_i8 conversion_231_t_in_0_fmt_zero_const_s8 = 65;

static const ai_u16 conv2d_188_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_188_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_188_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_188_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_188_t_in_0_shape_ch_const_u16 = 128;
static const ai_u16 conv2d_188_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_188_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_188_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_188_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_188_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_188_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0008069131290540099f, 0.0010215042857453227f, 0.0008606324554421008f, 0.0008791842265054584f, 0.0006358987302519381f, 0.0005845856503583491f, 0.0005028259474784136f, 0.0022639231756329536f, 0.001765571883879602f, 0.0019763268064707518f, 0.001189231057651341f, 0.0008530318737030029f, 0.0006690385635010898f, 0.0012867648620158434f, 0.0010051713325083256f, 0.0009088390506803989f, 0.00074385927291587f, 0.0005963199655525386f, 0.0005805736873298883f, 0.0003151525743305683f, 0.0008681653416715562f, 0.0010141978273168206f, 0.0007989512523636222f, 0.001342270988970995f, 0.0005798414349555969f, 0.0009485200280323625f, 0.0006957456935197115f, 0.0009835665114223957f, 0.0004605467838700861f, 0.0006925167981535196f, 0.000581395230256021f, 0.002065652050077915f, 0.0009045477490872145f, 0.0010603214614093304f, 0.0008618707652203739f, 0.001355288433842361f, 0.0018551028333604336f, 0.0007624647696502507f, 0.0003383170405868441f, 0.0013697859831154346f, 0.0009241422521881759f, 0.0012583842035382986f, 0.0028542603831738234f, 0.0009303922415710986f, 0.002300507389008999f, 0.0003682919195853174f, 0.001126767136156559f, 0.0011051481124013662f, 0.003928953781723976f, 0.0016206435393542051f, 0.0009917670395225286f, 0.0007420978508889675f, 0.003376362146809697f, 0.0005413402104750276f, 0.0015783177223056555f, 0.0008815929177217185f, 0.0013058282202109694f, 0.0008899896056391299f, 0.0004663584695663303f, 0.0014121087733656168f, 0.0009527170332148671f, 0.0015898473793640733f, 0.0014785754028707743f, 0.0010269128251820803f);
static const ai_layer_format_type conv2d_188_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_189_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_189_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_189_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_189_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_189_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_189_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_189_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_189_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_189_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_189_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_189_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_189_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_189_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.010283458046615124f, 0.003399694338440895f, 0.005422239191830158f, 0.009345141239464283f, 0.01102819200605154f, 0.004523296840488911f, 0.008192065171897411f, 0.0070808278396725655f, 0.006000503897666931f, 0.0028428900986909866f, 0.015776952728629112f, 0.003422592766582966f, 0.015928225591778755f, 0.0035182430874556303f, 0.0067057861015200615f, 0.008013572543859482f, 0.014479226432740688f, 0.013014220632612705f, 0.007369467057287693f, 0.028221452608704567f, 0.006320567801594734f, 0.007196526974439621f, 0.009387651458382607f, 0.005012684501707554f, 0.009380286559462547f, 0.006489817053079605f, 0.014934916980564594f, 0.009703658521175385f, 0.010470503009855747f, 0.005386840086430311f, 0.02346438728272915f, 0.008210883475840092f, 0.00603849021717906f, 0.02035105787217617f, 0.007522304076701403f, 0.005311594344675541f, 0.005088770762085915f, 0.007090256083756685f, 0.01650366187095642f, 0.005386507138609886f, 0.006617312785238028f, 0.005682486575096846f, 0.002939666388556361f, 0.005778743419796228f, 0.0062303561717271805f, 0.022317761555314064f, 0.004595967475324869f, 0.00693978276103735f, 0.003037773072719574f, 0.004671414382755756f, 0.010686350986361504f, 0.0065679894760251045f, 0.0012162033235654235f, 0.014869620092213154f, 0.005785307846963406f, 0.004859916400164366f, 0.0034110310953110456f, 0.007643559016287327f, 0.02288997732102871f, 0.005797015503048897f, 0.00766601599752903f, 0.004068550653755665f, 0.003404876682907343f, 0.011509611271321774f);
static const ai_u16 conv2d_189_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_189_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_190_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_190_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_190_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_190_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_190_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_190_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_190_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_190_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_190_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_190_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_190_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003266042796894908f, 0.001370685757137835f, 0.0011462168768048286f, 0.0009725549025461078f, 0.0027487468905746937f, 0.003939410671591759f, 0.0012233650777488947f, 0.0041974810883402824f, 0.003866273909807205f, 0.0036610921379178762f, 0.003950243350118399f, 0.004112758673727512f, 0.0055434866808354855f, 0.004875143524259329f, 0.0009906053310260177f, 0.0022937916219234467f, 0.0022681904956698418f, 0.0007628067396581173f, 0.0044036670587956905f, 0.005896099377423525f, 0.0024589032400399446f, 0.004251822829246521f, 0.0007546169799752533f, 0.0033622412011027336f, 0.0024403980933129787f, 0.001724496716633439f, 0.00262231077067554f, 0.004609290976077318f, 0.0013929778942838311f, 0.0012378396932035685f, 0.0014837856870144606f, 0.0010052202269434929f, 0.003880933625623584f, 0.0010897356551140547f, 0.002522890456020832f, 0.0015803093556314707f, 0.0010876477463170886f, 0.0033415809739381075f, 0.0031308033503592014f, 0.004948648624122143f, 0.0010508429259061813f, 0.004095950163900852f, 0.00449035782366991f, 0.0027632873971015215f, 0.0027883511502295732f, 0.0013307653134688735f, 0.00492216506972909f, 0.0007161824032664299f, 0.0023730676621198654f, 0.0014142480213195086f, 0.003919624723494053f, 0.0016260348493233323f, 0.0019100451609119773f, 0.00213645095936954f, 0.0023376483004540205f, 0.0032152929343283176f, 0.0013024406507611275f, 0.0008675211574882269f, 0.004442334175109863f, 0.0032744344789534807f, 0.004983014892786741f, 0.0014395008329302073f, 0.004924170672893524f, 0.0010933919111266732f);
static const ai_layer_format_type conv2d_190_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_191_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_191_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_191_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_191_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_191_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_191_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_191_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_191_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_191_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_191_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_191_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_191_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_191_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.009035765193402767f, 0.006145412568002939f, 0.01103673130273819f, 0.011049558408558369f, 0.009766105562448502f, 0.0021137103904038668f, 0.011737700551748276f, 0.0033569964580237865f, 0.003128565615043044f, 0.004245896823704243f, 0.004825008101761341f, 0.0037451370153576136f, 0.003566631581634283f, 0.0028635836206376553f, 0.005067391321063042f, 0.0032278194557875395f, 0.007889533415436745f, 0.014806292951107025f, 0.004518069792538881f, 0.00370676233433187f, 0.005231608636677265f, 0.0035898135975003242f, 0.005818779114633799f, 0.003265902865678072f, 0.003172350814566016f, 0.010651659220457077f, 0.005994812119752169f, 0.005998896900564432f, 0.004724912811070681f, 0.009333872236311436f, 0.005644221790134907f, 0.017287084832787514f, 0.003070515114814043f, 0.01267524529248476f, 0.0073090605437755585f, 0.007006049621850252f, 0.011316286399960518f, 0.0037132794968783855f, 0.0026337443850934505f, 0.0015368824824690819f, 0.007708960212767124f, 0.0031578396447002888f, 0.005313502624630928f, 0.004218856804072857f, 0.006324191577732563f, 0.017855267971754074f, 0.0022303240839391947f, 0.013815364800393581f, 0.0024619908072054386f, 0.005805846303701401f, 0.003088021883741021f, 0.011736985296010971f, 0.009731072932481766f, 0.0038170921616256237f, 0.004223916679620743f, 0.0031735519878566265f, 0.015922531485557556f, 0.016931802034378052f, 0.004254034720361233f, 0.00411056075245142f, 0.0035287465434521437f, 0.005786917172372341f, 0.002797469263896346f, 0.005656873341649771f);
static const ai_u16 conv2d_191_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_191_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_192_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_192_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_192_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_192_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_192_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_192_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_192_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_192_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_192_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_192_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_192_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002143129240721464f, 0.001137731596827507f, 0.0011110815685242414f, 0.0008148776250891387f, 0.0021475530229508877f, 0.0017940097022801638f, 0.001348840887658298f, 0.0019772963132709265f, 0.0036780473310500383f, 0.0012064962647855282f, 0.0017846939153969288f, 0.0007527125417254865f, 0.0009016553522087634f, 0.0026599173434078693f, 0.0018502026796340942f, 0.001555016147904098f, 0.001085631432943046f, 0.0012863092124462128f, 0.0012188451364636421f, 0.0005918262177146971f, 0.0010977227939292789f, 0.0020398141350597143f, 0.0023742783814668655f, 0.00045493035577237606f, 0.0022978978231549263f, 0.001049492391757667f, 0.0012318959925323725f, 0.0015665714163333178f, 0.0011918635573238134f, 0.000848904310259968f, 0.0018831943161785603f, 0.002291493583470583f, 0.00315278978087008f, 0.0020677007269114256f, 0.0024471667129546404f, 0.0007616574293933809f, 0.001564767793752253f, 0.002830616431310773f, 0.0006434890092350543f, 0.0014667153591290116f, 0.0009956294670701027f, 0.0034036908764392138f, 0.0022436717990785837f, 0.0017919762758538127f, 0.0025462741032242775f, 0.0016419761814177036f, 0.0015936157433316112f, 0.0016259219264611602f, 0.001156809856183827f, 0.0005917096859775484f, 0.002938520163297653f, 0.0017865132540464401f, 0.0013582265237346292f, 0.0021495171822607517f, 0.0022811435628682375f, 0.0021344395354390144f, 0.0012803839053958654f, 0.0018936306005343795f, 0.0032529984600842f, 0.005029365420341492f, 0.0019158724462613463f, 0.0013444098876789212f, 0.0026749621611088514f, 0.0006616733153350651f);
static const ai_layer_format_type conv2d_192_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_193_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_193_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_193_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_193_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_193_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_193_t_out_0_shape_ch_const_u16 = 3;
static const ai_i8 conv2d_193_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_193_t_out_0_fmt_zero_const_s8 = 100;
static const ai_float conv2d_193_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_193_t_out_0_fmt_scale_const_f32 = 0.3037444055080414f;
static const ai_float conv2d_193_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005332114174962044f, 0.016774876043200493f, 0.0022961159702390432f);
static const ai_layer_format_type conv2d_193_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_194_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_194_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_194_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_194_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_194_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_194_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_194_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_194_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_194_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_194_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_194_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_194_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_194_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.008419939316809177f, 0.0037495323922485113f, 0.010443792678415775f, 0.010578072629868984f, 0.005775582045316696f, 0.0071440208703279495f, 0.014922908507287502f, 0.0025205817073583603f, 0.005969648249447346f, 0.0029046155977994204f, 0.013607624918222427f, 0.006563189905136824f, 0.009905223734676838f, 0.00227260310202837f, 0.004069570451974869f, 0.018048113211989403f, 0.007672763895243406f, 0.0019734655506908894f, 0.008286119438707829f, 0.010134123265743256f, 0.0048470813781023026f, 0.0101134879514575f, 0.005190392956137657f, 0.006280791014432907f, 0.006903043482452631f, 0.00693559879437089f, 0.007306342478841543f, 0.004409858025610447f, 0.012240965850651264f, 0.005973914638161659f, 0.008149692788720131f, 0.003513459349051118f, 0.007469542324542999f, 0.0040569184347987175f, 0.015665637329220772f, 0.004058595281094313f, 0.0032349301036447287f, 0.007565306033939123f, 0.012599358335137367f, 0.007853418588638306f, 0.008767414838075638f, 0.006129693705588579f, 0.002663165098056197f, 0.006216778885573149f, 0.003766851034015417f, 0.010703327134251595f, 0.006325934547930956f, 0.007333899848163128f, 0.007438946049660444f, 0.0034254761412739754f, 0.004863354377448559f, 0.005687229335308075f, 0.001452274969778955f, 0.004990104120224714f, 0.0033994487021118402f, 0.0038397633470594883f, 0.004425127059221268f, 0.008224421180784702f, 0.0017662531463429332f, 0.0025580646470189095f, 0.008101372048258781f, 0.0076175048016011715f, 0.003318533068522811f, 0.009714547544717789f);
static const ai_u16 conv2d_194_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_194_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_195_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_195_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_195_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_195_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_195_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_195_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_195_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_195_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_195_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_195_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_195_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003867389401420951f, 0.002849232405424118f, 0.001106114825233817f, 0.006521440576761961f, 0.0030038878321647644f, 0.0024748973082751036f, 0.0033843659330159426f, 0.0018254092428833246f, 0.010066745802760124f, 0.0034068336244672537f, 0.005740433000028133f, 0.0032010020222514868f, 0.0018861155258491635f, 0.007564303930848837f, 0.0014556377427652478f, 0.0032690640073269606f, 0.007653042674064636f, 0.013712543062865734f, 0.0011850676964968443f, 0.0028127781115472317f, 0.005206624511629343f, 0.006662409286946058f, 0.0022482646163553f, 0.002417377894744277f, 0.003322439268231392f, 0.0026449940633028746f, 0.008071014657616615f, 0.0031294587533921003f, 0.0016359122237190604f, 0.0030125987250357866f, 0.0046030986122787f, 0.0014288644306361675f, 0.001849619671702385f, 0.002598395338281989f, 0.0030584970954805613f, 0.0019859164021909237f, 0.0034839475993067026f, 0.0018151558469980955f, 0.002200930844992399f, 0.0025021741166710854f, 0.001572471926920116f, 0.0019803789909929037f, 0.00234418292529881f, 0.0038994005881249905f, 0.008075031451880932f, 0.0025501574855297804f, 0.0011067534796893597f, 0.0007209839532151818f, 0.0034062564373016357f, 0.0036013622302562f, 0.0023942359257489443f, 0.0038442332297563553f, 0.0012815549271181226f, 0.004824122413992882f, 0.0022708862088620663f, 0.0013851465191692114f, 0.00543400039896369f, 0.0009242055239155889f, 0.0014672887045890093f, 0.003159652231261134f, 0.003295536618679762f, 0.006093871314078569f, 0.0015323256375268102f, 0.003743701381608844f);
static const ai_layer_format_type conv2d_195_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_196_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_196_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_196_pad_before_t_in_0_shape_h_const_u32 = 30;

static const ai_u16 conv2d_196_t_in_0_shape_w_const_u16 = 32;
static const ai_u16 conv2d_196_t_in_0_shape_h_const_u16 = 32;
static const ai_u16 conv2d_196_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_196_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_196_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_196_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_196_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_196_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_196_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_196_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004063849803060293f, 0.003935853485018015f, 0.008991044014692307f, 0.0025176608469337225f, 0.0047980258241295815f, 0.0026873666793107986f, 0.003359786933287978f, 0.010910432785749435f, 0.0023822684306651354f, 0.011650017462670803f, 0.002855725586414337f, 0.0027044485323131084f, 0.007869042456150055f, 0.0011200904846191406f, 0.003145380411297083f, 0.004894041921943426f, 0.0020594215020537376f, 0.0006794265937060118f, 0.012648980133235455f, 0.0061206091195344925f, 0.002034948905929923f, 0.001883094315417111f, 0.005571761168539524f, 0.0048414114862680435f, 0.005875314585864544f, 0.006169591564685106f, 0.0032161411363631487f, 0.0028814065735787153f, 0.005096046254038811f, 0.004280433524399996f, 0.0023662338498979807f, 0.003490649862214923f, 0.005720408167690039f, 0.0064309826120734215f, 0.0044976272620260715f, 0.0030573487747460604f, 0.0028336248360574245f, 0.004096589051187038f, 0.010450542904436588f, 0.003637975547462702f, 0.009633434936404228f, 0.007318608928471804f, 0.004775566048920155f, 0.0056536211632192135f, 0.005082764662802219f, 0.004969025496393442f, 0.009732747450470924f, 0.020146919414401054f, 0.0026343027129769325f, 0.006282282993197441f, 0.005911757238209248f, 0.011422687210142612f, 0.0031241863034665585f, 0.0013174922205507755f, 0.004004757851362228f, 0.019809750840067863f, 0.0030078014824539423f, 0.011130713857710361f, 0.010728443041443825f, 0.003186960006132722f, 0.0035352434497326612f, 0.0029011270962655544f, 0.006672533694654703f, 0.0022772601805627346f);
static const ai_u16 conv2d_196_t_out_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_196_t_out_0_shape_h_const_u16 = 30;

static const ai_u16 conv2d_197_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_197_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_197_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_197_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_197_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_197_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_197_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_197_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_197_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_197_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_197_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0012415454257279634f, 0.0033321077935397625f, 0.0020992830395698547f, 0.0017136819660663605f, 0.002052668947726488f, 0.002074253046885133f, 0.0013463919749483466f, 0.0018629259429872036f, 0.0005697544547729194f, 0.0020414497703313828f, 0.0007943325908854604f, 0.0016038527246564627f, 0.0011497755767777562f, 0.000880486739333719f, 0.0006227234844118357f, 0.0017664474435150623f, 0.0009223743691109121f, 0.001050862716510892f, 0.0009451748919673264f, 0.00214826175943017f, 0.0009937825379893184f, 0.0014222003519535065f, 0.0006733649643138051f, 0.0007939267670735717f, 0.00149779103230685f, 0.0010455091251060367f, 0.0015093734255060554f, 0.0017784443916752934f, 0.0007390825194306672f, 0.0010457043536007404f, 0.0018541640602052212f, 0.0015301043167710304f, 0.0009217744809575379f, 0.0008380859508179128f, 0.004001045599579811f, 0.0023385551758110523f, 0.0019302534637972713f, 0.0015519020380452275f, 0.0009396313107572496f, 0.0016711989883333445f, 0.007388388272374868f, 0.0016985940746963024f, 0.0014940797118470073f, 0.0015065718907862902f, 0.0013308852212503552f, 0.0019432611297816038f, 0.0016304712044075131f, 0.0011441751848906279f, 0.0010808525839820504f, 0.0009360563708469272f, 0.0035407249815762043f, 0.0012025443138554692f, 0.0022926107048988342f, 0.0021009910851716995f, 0.000960871169809252f, 0.0006007604533806443f, 0.002703715581446886f, 0.0009040537988767028f, 0.001083647133782506f, 0.0010331299854442477f, 0.001486685941927135f, 0.001291068154387176f, 0.002208201214671135f, 0.0012183610815554857f);
static const ai_layer_format_type conv2d_197_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_199_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_199_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_199_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_199_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_199_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_199_t_out_0_shape_ch_const_u16 = 12;
static const ai_i8 conv2d_199_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_199_t_out_0_fmt_zero_const_s8 = 100;
static const ai_float conv2d_199_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_199_t_out_0_fmt_scale_const_f32 = 0.3037444055080414f;
static const ai_float conv2d_199_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.00985762570053339f, 0.021376686170697212f, 0.0039523895829916f, 0.00725135812535882f, 0.13338129222393036f, 0.002206208882853389f, 0.016935033723711967f, 0.013683822005987167f, 0.007988132536411285f, 0.007256724406033754f, 0.43437689542770386f, 0.00218330230563879f);
static const ai_layer_format_type conv2d_199_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_198_t_in_0_shape_w_const_u16 = 30;
static const ai_u16 conv2d_198_t_in_0_shape_h_const_u16 = 30;
static const ai_u16 conv2d_198_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_198_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_198_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_198_t_out_0_shape_ch_const_u16 = 3;
static const ai_i8 conv2d_198_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_198_t_out_0_fmt_zero_const_s8 = 100;
static const ai_float conv2d_198_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_198_t_out_0_fmt_scale_const_f32 = 0.3037444055080414f;
static const ai_float conv2d_198_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.014449534937739372f, 0.010287484154105186f, 0.005352831445634365f);
static const ai_layer_format_type conv2d_198_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u32 conversion_201_t_out_0_shape_h_w_ch_d_prod_const_u32 = 16200;
static const ai_float conversion_201_t_in_0_fmt_scale_const_f32 = 0.3037444055080414f;
static const ai_i8 conversion_201_t_in_0_fmt_zero_const_s8 = 100;

static const ai_u16 conv2d_158_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_158_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_158_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_158_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_158_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_158_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_158_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_158_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_158_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_158_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_158_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0014455369673669338f, 0.0014633818063884974f, 0.002062832936644554f, 0.0016435538418591022f, 0.001936280052177608f, 0.0014400117797777057f, 0.0015988181112334132f, 0.004455380607396364f, 0.0008385252440348268f, 0.0017087184824049473f, 0.001372477156110108f, 0.0013842004118487239f, 0.003310468280687928f, 0.0034100066404789686f, 0.0020751149859279394f, 0.00255018868483603f, 0.0017638615099713206f, 0.001957426080480218f, 0.0007500220090150833f, 0.001952150254510343f, 0.007141632493585348f, 0.0015623404178768396f, 0.0009116127039305866f, 0.0007629543542861938f, 0.0008401743252761662f, 0.0013405735371634364f, 0.005512997508049011f, 0.001443167100660503f, 0.0071929702535271645f, 0.0023265948984771967f, 0.003486868692561984f, 1.8393022401141934e-05f, 0.0011553497752174735f, 0.0036837076768279076f, 0.0014697593869641423f, 0.005530680995434523f, 0.0016640563262626529f, 0.008897058665752411f, 0.0007304699392989278f, 0.0012128317030146718f, 0.0016227953601628542f, 0.0022236821241676807f, 0.00181387469638139f, 0.0017218714347109199f, 0.0009349054889753461f, 0.002130514243617654f, 0.0043651810847222805f, 0.0015318727819249034f, 0.0010511304717510939f, 0.0035763701889663935f, 0.0048611825332045555f, 0.0017935120267793536f, 0.001697028405033052f, 0.002445522230118513f, 0.0006021101726219058f, 0.0017820579232648015f, 0.003426151117309928f, 0.0033725998364388943f, 0.0009412103099748492f, 0.0010233219945803285f, 0.0051368228159844875f, 0.004099514335393906f, 0.0012435783864930272f, 0.005720139015465975f);
static const ai_layer_format_type conv2d_158_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_159_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_159_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_159_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_159_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_159_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_159_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_159_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_159_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_159_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_159_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_159_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_159_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_159_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.004608875140547752f, 0.023152297362685204f, 0.0030801850371062756f, 0.011964471079409122f, 0.009668992832303047f, 0.009454607032239437f, 0.003152782330289483f, 0.0027344785630702972f, 0.009515318088233471f, 0.007306217681616545f, 0.010354896076023579f, 0.03454035520553589f, 0.0031931723933666945f, 0.0036097546108067036f, 0.004190500359982252f, 0.0037564660888165236f, 0.0023500556126236916f, 0.005990555975586176f, 0.014574605971574783f, 0.00611889036372304f, 0.003275778843089938f, 0.005699316039681435f, 0.027739061042666435f, 0.011449165642261505f, 0.010229547508060932f, 0.00981101393699646f, 0.00404404615983367f, 0.025728726759552956f, 0.003622546559199691f, 0.005919502582401037f, 0.0025261288974434137f, 0.010417575016617775f, 0.03199626877903938f, 0.0038733663968741894f, 0.004826726857572794f, 0.0035619759000837803f, 0.04113960266113281f, 0.0020429943688213825f, 0.0067505864426493645f, 0.006302857305854559f, 0.0031762614380568266f, 0.0039582387544214725f, 0.006482808850705624f, 0.0051708887331187725f, 0.00657005375251174f, 0.003364441217854619f, 0.0037683933041989803f, 0.016876723617315292f, 0.012724792584776878f, 0.0032886744011193514f, 0.001603120588697493f, 0.02343161776661873f, 0.008953790180385113f, 0.003762219799682498f, 0.010228663682937622f, 0.0036586876958608627f, 0.0031099598854780197f, 0.002135651186108589f, 0.006137920543551445f, 0.01750502921640873f, 0.00395192438736558f, 0.004208648111671209f, 0.012471302412450314f, 0.0013705396559089422f);
static const ai_u16 conv2d_159_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_159_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_160_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_160_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_160_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_160_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_160_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_160_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_160_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_160_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_160_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_160_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_160_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.003867394058033824f, 0.001192722120322287f, 0.0020102683920413256f, 0.0012455887626856565f, 0.003920007962733507f, 0.003123664762824774f, 0.001342470059171319f, 0.004870376083999872f, 0.001788867055438459f, 0.003796736244112253f, 0.004414704162627459f, 0.0033399732783436775f, 0.0015120382886379957f, 0.0009086350910365582f, 0.002149393083527684f, 0.002662298269569874f, 0.003619622439146042f, 0.0037803128361701965f, 0.0016775422263890505f, 0.004178396426141262f, 0.004730724263936281f, 0.0013129786821082234f, 0.003005189588293433f, 0.0022058773320168257f, 0.0032154845539480448f, 0.001710184384137392f, 0.004385608714073896f, 0.0033877806272357702f, 0.001444920664653182f, 0.001473314710892737f, 0.006029114127159119f, 0.004948299378156662f, 0.0020914850756525993f, 0.009894981980323792f, 0.002846772549673915f, 0.0008732372662052512f, 0.003976212348788977f, 0.0021760049276053905f, 0.0021388232707977295f, 0.001649404875934124f, 0.0014026474673300982f, 0.0007231036433950067f, 0.012236437760293484f, 0.0012216864852234721f, 0.0006712218164466321f, 0.005298156291246414f, 0.007685283664613962f, 0.0028950220439583063f, 0.003444472560659051f, 0.005452104844152927f, 0.004287374671548605f, 0.002321348525583744f, 0.005251846741884947f, 0.0047120582312345505f, 0.0026481172535568476f, 0.0020675677806138992f, 0.0017588561167940497f, 0.005042809993028641f, 0.0009335140930488706f, 0.005761344917118549f, 0.004599045030772686f, 0.0013568374561145902f, 0.005118490196764469f, 0.0016955427126958966f);
static const ai_layer_format_type conv2d_160_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_161_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_161_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_161_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_161_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_161_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_161_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_161_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_161_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_161_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_161_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_161_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_161_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_161_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.008165376260876656f, 0.01664678566157818f, 0.013692008331418037f, 0.012076609767973423f, 0.0023706781212240458f, 0.00453566201031208f, 0.005979439709335566f, 0.0053456746973097324f, 0.007165752351284027f, 0.004164169542491436f, 0.004460025578737259f, 0.0042237332090735435f, 0.008009463548660278f, 0.02153913676738739f, 0.004804644733667374f, 0.002867818810045719f, 0.004467226564884186f, 0.00359594589099288f, 0.0037568698171526194f, 0.0047423564828932285f, 0.0024222738575190306f, 0.002773304469883442f, 0.003506532870233059f, 0.013153815641999245f, 0.0031933255959302187f, 0.01803947426378727f, 0.002506365766748786f, 0.003121674759313464f, 0.00018485177133698016f, 0.011626200750470161f, 0.002672772388905287f, 0.0014892983017489314f, 0.018104003742337227f, 0.002733927685767412f, 0.007724628783762455f, 0.032725848257541656f, 0.0030668822582811117f, 0.011296777985990047f, 0.0042201923206448555f, 0.0049333577044308186f, 0.00908418744802475f, 0.013321302831172943f, 0.0018657534383237362f, 0.003898407332599163f, 0.032464753836393356f, 0.0031042166519910097f, 0.0035034155007451773f, 0.00404978496953845f, 0.004209292121231556f, 0.0017070010071620345f, 0.002549188444390893f, 0.004457679111510515f, 0.0077958619222044945f, 0.007593460846692324f, 0.005468511022627354f, 0.007656584493815899f, 0.010912998579442501f, 0.002528690965846181f, 0.026914900168776512f, 0.004771152511239052f, 0.005547686479985714f, 0.012141088955104351f, 0.00551641546189785f, 0.0029215619433671236f);
static const ai_u16 conv2d_161_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_161_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_162_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_162_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_162_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_162_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_162_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_162_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_162_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_162_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_162_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_162_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_162_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0022741404827684164f, 0.0039405906572937965f, 0.0032992714550346136f, 0.00262715807184577f, 0.0033613319974392653f, 0.0028580562211573124f, 0.0025556343607604504f, 0.0029909806326031685f, 0.0022903685458004475f, 0.0029315382707864046f, 0.0013508478878065944f, 0.0027647989336401224f, 0.0013674055226147175f, 0.0036711376160383224f, 0.0045885490253567696f, 0.0021910201758146286f, 0.0016722579021006823f, 0.0037191626615822315f, 0.0028878876473754644f, 0.003643154166638851f, 0.004507341422140598f, 0.0037970193661749363f, 0.002767688361927867f, 0.0020657405257225037f, 0.003601428586989641f, 0.002794589614495635f, 0.0017337281024083495f, 0.0014971938217058778f, 0.0015405573649331927f, 0.002024965127930045f, 0.002351763192564249f, 0.002716451184824109f, 0.0026032128371298313f, 0.003631115658208728f, 0.001020957948639989f, 0.0018339504022151232f, 0.002163450000807643f, 0.0007452600402757525f, 0.004320516716688871f, 0.002157762413844466f, 0.0020386294927448034f, 0.0012328698066994548f, 0.002584905596449971f, 0.0009283630643039942f, 0.002342549152672291f, 0.004083000589162111f, 0.0025364442262798548f, 0.0038682192098349333f, 0.002863367088139057f, 0.0023209634236991405f, 0.0033963911700993776f, 0.0016816892893984914f, 0.0012734619667753577f, 0.0009203716181218624f, 0.001955648185685277f, 0.0031038045417517424f, 0.0033278728369623423f, 0.001094613689929247f, 0.0020564161241054535f, 0.0030210393015295267f, 0.002437867224216461f, 0.0016035368898883462f, 0.003828439861536026f, 0.005169002339243889f);
static const ai_layer_format_type conv2d_162_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_163_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_163_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_163_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_163_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_163_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_163_t_out_0_shape_ch_const_u16 = 3;
static const ai_i8 conv2d_163_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_163_t_out_0_fmt_zero_const_s8 = 83;
static const ai_float conv2d_163_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_163_t_out_0_fmt_scale_const_f32 = 0.17296898365020752f;
static const ai_float conv2d_163_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005750247742980719f, 0.022429853677749634f, 0.0023165252059698105f);
static const ai_layer_format_type conv2d_163_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_164_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_164_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_164_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_164_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_164_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_164_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_164_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_164_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_164_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_164_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_164_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_164_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_164_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.005135944113135338f, 0.010026739910244942f, 0.0035482277162373066f, 0.012523256242275238f, 0.004615843761712313f, 0.005118320696055889f, 0.013417387381196022f, 0.002665838459506631f, 0.013592137955129147f, 0.003344204043969512f, 0.011979746632277966f, 0.011044547893106937f, 0.0014597362605854869f, 0.0035479215439409018f, 0.004572390113025904f, 0.002189406892284751f, 0.002832662547007203f, 0.0028366486076265574f, 0.01999381184577942f, 0.0030101770535111427f, 0.002339164959266782f, 0.013364084996283054f, 0.014399837702512741f, 0.004263275768607855f, 0.021903306245803833f, 0.00513338390737772f, 0.00255178427323699f, 0.015683365985751152f, 0.0010634352220222354f, 0.011936189606785774f, 0.006213312968611717f, 0.034712016582489014f, 0.01249869167804718f, 0.0057845404371619225f, 0.002231062389910221f, 0.0016617293003946543f, 0.01783532090485096f, 0.0038869285490363836f, 0.010803421027958393f, 0.005594218615442514f, 0.005620856303721666f, 0.005954545922577381f, 0.0032800016924738884f, 0.002085089450702071f, 0.004077448975294828f, 0.003849947825074196f, 0.002590797608718276f, 0.010845789685845375f, 0.010759885422885418f, 0.002848004922270775f, 0.0018821521662175655f, 0.011673357337713242f, 0.009661238640546799f, 0.002423029625788331f, 0.0073010725900530815f, 0.006751311011612415f, 0.0035852291621267796f, 0.0016696819802746177f, 0.008873824030160904f, 0.009553988464176655f, 0.004407938569784164f, 0.002582929562777281f, 0.012712124735116959f, 0.002134252805262804f);
static const ai_u16 conv2d_164_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_164_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_165_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_165_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_165_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_165_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_165_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_165_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_165_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_165_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_165_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_165_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_165_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0005525200976990163f, 0.0009820983977988362f, 0.0023328354582190514f, 0.011793439276516438f, 0.0008419390069320798f, 0.001328346668742597f, 0.003244700375944376f, 0.0009040922741405666f, 0.0042733196169137955f, 0.0029454391915351152f, 0.0014153810916468501f, 0.0019896819721907377f, 0.004593327175825834f, 0.0015118290903046727f, 0.002998796058818698f, 0.005175905302166939f, 0.0022043115459382534f, 0.002219694433733821f, 0.005738209467381239f, 0.0009036752744577825f, 0.003615724854171276f, 0.0009858941193670034f, 0.004610610660165548f, 0.0016155035700649023f, 0.004764069803059101f, 0.004969533067196608f, 0.0014118048129603267f, 0.0048455833457410336f, 0.006083472166210413f, 0.004793877247720957f, 0.0032799970358610153f, 0.0037810825742781162f, 0.00139858468901366f, 0.0011621316662058234f, 0.0011520570842549205f, 0.0014603049494326115f, 0.0007816301076672971f, 0.003809576388448477f, 0.002289827913045883f, 0.005113584920763969f, 0.00228745024651289f, 0.005988918710500002f, 0.0031355132814496756f, 0.00380415515974164f, 0.004535140469670296f, 0.0012684098910540342f, 0.0008254090207628906f, 0.0009886440820991993f, 0.0007092361920513213f, 0.0020952948834747076f, 0.003050190629437566f, 0.0018770525930449367f, 0.004990759771317244f, 0.005702508147805929f, 0.0017769476398825645f, 0.0023560193367302418f, 0.0013798405416309834f, 0.001487739267759025f, 0.004655105527490377f, 0.001692041172645986f, 0.0008980745333246887f, 0.0020133894868195057f, 0.0014181263977661729f, 0.0009464093018323183f);
static const ai_layer_format_type conv2d_165_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_i8 conv2d_166_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_166_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_166_pad_before_t_in_0_shape_h_const_u32 = 60;

static const ai_u16 conv2d_166_t_in_0_shape_w_const_u16 = 62;
static const ai_u16 conv2d_166_t_in_0_shape_h_const_u16 = 62;
static const ai_u16 conv2d_166_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_166_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_166_l_stride_0_const_u16 = 1;
static const ai_i8 conv2d_166_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_166_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_166_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_166_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_166_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.015220950357615948f, 0.009558841586112976f, 0.012435599230229855f, 0.001428741728886962f, 0.010946420952677727f, 0.006762842647731304f, 0.002815895015373826f, 0.016766104847192764f, 0.00868417602032423f, 0.01827658899128437f, 0.00731823081150651f, 0.006513032130897045f, 0.005658474285155535f, 0.009004691615700722f, 0.005121760070323944f, 0.0034545285161584616f, 0.006556117907166481f, 0.004670593421906233f, 0.003494055476039648f, 0.0033806185238063335f, 0.007516578771173954f, 0.009246333502233028f, 0.008509809151291847f, 0.003520890139043331f, 0.0022481484338641167f, 0.004366063978523016f, 0.003155752085149288f, 0.008134004659950733f, 0.003300377866253257f, 0.002531670033931732f, 0.01405130885541439f, 0.012380479834973812f, 0.004328754264861345f, 0.00456270994618535f, 0.011441851034760475f, 0.007484008092433214f, 0.02005508914589882f, 0.005012639798223972f, 0.00378810684196651f, 0.0048066978342831135f, 0.002536582527682185f, 0.003826492466032505f, 0.006087569985538721f, 0.0029862753581255674f, 0.004210243932902813f, 0.0030173242557793856f, 0.018050435930490494f, 0.008108924143016338f, 0.011904800310730934f, 0.02691766805946827f, 0.0064190709963440895f, 0.005012232344597578f, 0.004035176709294319f, 0.003264157334342599f, 0.00536432396620512f, 0.007897645235061646f, 0.00880649033933878f, 0.005777574144303799f, 0.004207633435726166f, 0.004137271083891392f, 0.011450331658124924f, 0.01656324602663517f, 0.0070756278000772f, 0.008339588530361652f);
static const ai_u16 conv2d_166_t_out_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_166_t_out_0_shape_h_const_u16 = 60;

static const ai_u16 conv2d_167_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_167_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_167_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_167_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_167_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_167_t_out_0_shape_ch_const_u16 = 64;
static const ai_i8 conv2d_167_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_167_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_167_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_167_t_out_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_167_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0010400126921012998f, 0.0016353885876014829f, 0.0011437039356678724f, 0.002025737427175045f, 0.0010616877116262913f, 0.0034945490770041943f, 0.0010945224203169346f, 0.002261389046907425f, 0.0007599092205055058f, 0.0015076068229973316f, 0.0013091729488223791f, 0.0024592787958681583f, 0.000364452920621261f, 0.0016573058674111962f, 0.0015874875243753195f, 0.002476001624017954f, 0.0010089627467095852f, 0.0014810070861130953f, 0.0007216809899546206f, 0.0030382568947970867f, 0.001372020342387259f, 0.0014948577154427767f, 0.0008878426160663366f, 0.0026774327270686626f, 0.0019104864913970232f, 0.0019016203004866838f, 0.0013921345816925168f, 0.002083306200802326f, 0.0009122692863456905f, 0.0012792466441169381f, 0.0006918329745531082f, 0.0016187095316126943f, 0.0006791416089981794f, 0.0010569854639470577f, 0.0008248235681094229f, 0.001982300076633692f, 0.0016765753971412778f, 0.0023290652316063643f, 0.0009562158957123756f, 0.0014672053512185812f, 0.0014704636996611953f, 0.0011097945971414447f, 0.000763436546549201f, 0.003803031053394079f, 0.0018789152381941676f, 0.0017798513872548938f, 0.001620162627659738f, 0.001188340480439365f, 0.0017895082710310817f, 0.0016603106632828712f, 0.000795557105448097f, 0.0007696463144384325f, 0.002350481227040291f, 0.002515529515221715f, 0.001981089124456048f, 0.0035812228452414274f, 0.0023797862231731415f, 0.0008644250920042396f, 0.007583125494420528f, 0.006352531258016825f, 0.0021791323088109493f, 0.0017917132936418056f, 0.000901365710888058f, 0.0010405449429526925f);
static const ai_layer_format_type conv2d_167_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_169_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_169_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_169_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_169_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_169_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_169_t_out_0_shape_ch_const_u16 = 12;
static const ai_i8 conv2d_169_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_169_t_out_0_fmt_zero_const_s8 = 83;
static const ai_float conv2d_169_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_169_t_out_0_fmt_scale_const_f32 = 0.17296898365020752f;
static const ai_float conv2d_169_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.011666462756693363f, 0.01988423988223076f, 0.005039030220359564f, 0.006470447406172752f, 0.04940052703022957f, 0.0022040868643671274f, 0.010113405995070934f, 0.00976125244051218f, 0.004559660796076059f, 0.006316917482763529f, 0.03854653239250183f, 0.002171898726373911f);
static const ai_layer_format_type conv2d_169_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;

static const ai_u16 conv2d_168_t_in_0_shape_w_const_u16 = 60;
static const ai_u16 conv2d_168_t_in_0_shape_h_const_u16 = 60;
static const ai_u16 conv2d_168_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_168_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_168_t_in_0_shape_ch_const_u16 = 64;
static const ai_u16 conv2d_168_t_out_0_shape_ch_const_u16 = 3;
static const ai_i8 conv2d_168_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_168_t_out_0_fmt_zero_const_s8 = 83;
static const ai_float conv2d_168_t_in_0_fmt_scale_const_f32 = 0.0235294122248888f;
static const ai_float conv2d_168_t_out_0_fmt_scale_const_f32 = 0.17296898365020752f;
static const ai_float conv2d_168_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.019356198608875275f, 0.015719164162874222f, 0.007860010489821434f);
static const ai_layer_format_type conv2d_168_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_u32 conversion_171_t_out_0_shape_h_w_ch_d_prod_const_u32 = 64800;
static const ai_float conversion_171_t_in_0_fmt_scale_const_f32 = 0.17296898365020752f;
static const ai_i8 conversion_171_t_in_0_fmt_zero_const_s8 = 83;
STAI_API_ENTRY
stai_return_code stai_network_run(
  stai_network* network,
  const stai_run_mode mode)
{
   STAI_UNUSED(mode)
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  _STAI_SET_ERROR(net_ctx, (net_ctx->_flags & STAI_FLAG_ACTIVATIONS) != STAI_FLAG_ACTIVATIONS,
        STAI_ERROR_NETWORK_INVALID_ACTIVATIONS_PTR, net_ctx->_return_code)

  _STAI_SET_ERROR(net_ctx, (net_ctx->_flags & STAI_FLAG_INPUTS) != STAI_FLAG_INPUTS,
                  STAI_ERROR_NETWORK_INVALID_IN_PTR, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, (net_ctx->_flags & STAI_FLAG_OUTPUTS) != STAI_FLAG_OUTPUTS,
                  STAI_ERROR_NETWORK_INVALID_OUT_PTR, net_ctx->_return_code)

  _STAI_SET_ERROR(net_ctx, (net_ctx->_flags & STAI_FLAG_WEIGHTS) != STAI_FLAG_WEIGHTS,
                  STAI_ERROR_NETWORK_INVALID_WEIGHTS_PTR, net_ctx->_return_code)


  /* LITE_KERNEL_SECTION BEGIN conversion_0 */
  {
      const ai_u8* conversion_0_t_in_0_ptr_const_u8 = (ai_u8*)(net_ctx->_inputs[0] + 0);
    ai_i8* conversion_0_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 260284);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(0, 1, {(stai_ptr) conversion_0_t_in_0_ptr_const_u8});
    
  forward_lite_node_convert_integer_iu8os8(conversion_0_t_in_0_ptr_const_u8, conversion_0_t_out_0_ptr_s8, conversion_0_t_in_0_shape_h_w_ch_d_prod_const_u32, 1.0f, conversion_0_t_in_0_fmt_zero_const_u8, conversion_0_t_out_0_fmt_zero_const_s8);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(0, 1, {(stai_ptr) conversion_0_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conversion_0 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_1 */
  {
      const ai_i8* conv2d_1_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 260284);
    const ai_i8* conv2d_1_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 0);
    const ai_i32* conv2d_1_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 324);
    ai_i8* conv2d_1_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 257392);
    ai_i16* conv2d_1_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 951488);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(1, 1, {(stai_ptr) conv2d_1_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_rgb_sssa8_ch(conv2d_1_t_in_0_ptr_const_s8, conv2d_1_t_in_0_shape_w_const_u16, conv2d_1_t_weight_0_ptr_const_s8, conv2d_1_t_out_0_shape_ch_const_u16, conv2d_1_t_weight_0_shape_w_const_u16, conv2d_1_l_pad_W_0_const_s32, conv2d_1_l_stride_0_const_u16, conv2d_1_t_weight_1_ptr_const_s32, conv2d_1_t_in_0_fmt_zero_const_s8, conv2d_1_t_out_0_fmt_zero_const_s8, conv2d_1_t_in_0_fmt_scale_const_f32, conv2d_1_t_out_0_fmt_scale_const_f32, conv2d_1_t_weight_0_fmt_scale_const_f32, conv2d_1_l_out_ch_format_const_layer_format_type, conv2d_1_t_out_0_ptr_s8, conv2d_1_t_out_0_shape_w_const_u16, 224, conv2d_1_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(1, 1, {(stai_ptr) conv2d_1_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_1 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_2_pad_before */
  {
      const ai_ptr conv2d_2_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 257392);
    ai_ptr conv2d_2_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 245824);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(2, 1, {(stai_ptr) conv2d_2_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_2_pad_before_t_in_0_ptr_const_ptr, conv2d_2_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_2_pad_before_v_pad_constant_value_const_s8), conv2d_2_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_2_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(2880), (ai_i32)(2904), (ai_i32)(2904), (ai_i32)(12), (ai_i32)(12));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(2, 1, {(stai_ptr) conv2d_2_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_2_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_2 */
  {
      const ai_i8* conv2d_2_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 245824);
    const ai_i8* conv2d_2_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 372);
    const ai_i32* conv2d_2_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 2100);
    ai_i8* conv2d_2_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 17344);
    ai_i16* conv2d_2_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 951136);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(2, 1, {(stai_ptr) conv2d_2_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_deep_3x3_sssa8_ch(conv2d_2_t_in_0_ptr_const_s8, conv2d_2_t_in_0_shape_w_const_u16, conv2d_2_t_in_0_shape_h_const_u16, conv2d_2_t_in_0_shape_ch_const_u16, conv2d_2_t_weight_0_ptr_const_s8, conv2d_2_t_out_0_shape_ch_const_u16, conv2d_2_t_weight_1_ptr_const_s32, conv2d_2_t_in_0_fmt_zero_const_s8, conv2d_2_t_out_0_fmt_zero_const_s8, conv2d_2_t_in_0_fmt_scale_const_f32, conv2d_2_t_out_0_fmt_scale_const_f32, conv2d_2_t_weight_0_fmt_scale_const_f32, conv2d_2_l_out_ch_format_const_layer_format_type, conv2d_2_t_out_0_ptr_s8, conv2d_2_t_out_0_shape_w_const_u16, conv2d_2_t_out_0_shape_h_const_u16, 1, 576, conv2d_2_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(2, 1, {(stai_ptr) conv2d_2_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_2 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_3_pad_before */
  {
      const ai_ptr conv2d_3_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 17344);
    ai_ptr conv2d_3_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 1920);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(3, 1, {(stai_ptr) conv2d_3_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_3_pad_before_t_in_0_ptr_const_ptr, conv2d_3_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_3_pad_before_v_pad_constant_value_const_s8), conv2d_3_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_3_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(0), (ai_i32)(7744), (ai_i32)(0), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(3, 1, {(stai_ptr) conv2d_3_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_3_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_3 */
  {
      const ai_i8* conv2d_3_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 1920);
    const ai_i8* conv2d_3_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 2164);
    const ai_i32* conv2d_3_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 2308);
    ai_i8* conv2d_3_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    ai_i16* conv2d_3_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 947120);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(3, 1, {(stai_ptr) conv2d_3_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_3_t_in_0_ptr_const_s8, conv2d_3_t_in_0_shape_w_const_u16, conv2d_3_t_in_0_shape_h_const_u16, conv2d_3_t_in_0_shape_ch_const_u16, conv2d_3_t_weight_0_ptr_const_s8, conv2d_3_l_stride_1_const_u16, conv2d_3_l_stride_0_const_u16, conv2d_3_t_weight_1_ptr_const_s32, conv2d_3_t_in_0_fmt_zero_const_s8, conv2d_3_t_out_0_fmt_zero_const_s8, conv2d_3_t_in_0_fmt_scale_const_f32, conv2d_3_t_out_0_fmt_scale_const_f32, conv2d_3_t_weight_0_fmt_scale_const_f32, conv2d_3_t_out_0_ptr_s8, conv2d_3_t_out_0_shape_w_const_u16, conv2d_3_t_out_0_shape_h_const_u16, 0, 4592, conv2d_3_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(3, 1, {(stai_ptr) conv2d_3_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_3 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_4 */
  {
      const ai_i8* conv2d_4_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_4_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 2372);
    const ai_i32* conv2d_4_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 2884);
    ai_i8* conv2d_4_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 230656);
    ai_i16* conv2d_4_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 230400);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(4, 1, {(stai_ptr) conv2d_4_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_4_t_in_0_ptr_const_s8, conv2d_4_t_in_0_shape_w_const_u16, conv2d_4_t_in_0_shape_h_const_u16, conv2d_4_l_stride_1_const_u16, conv2d_4_l_stride_0_const_u16, conv2d_4_t_in_0_shape_ch_const_u16, conv2d_4_t_weight_0_ptr_const_s8, conv2d_4_t_out_0_shape_ch_const_u16, conv2d_4_t_weight_1_ptr_const_s32, conv2d_4_t_in_0_fmt_zero_const_s8, conv2d_4_t_out_0_fmt_zero_const_s8, conv2d_4_t_in_0_fmt_scale_const_f32, conv2d_4_t_out_0_fmt_scale_const_f32, conv2d_4_t_weight_0_fmt_scale_const_f32, conv2d_4_l_out_ch_format_const_layer_format_type, conv2d_4_t_out_0_ptr_s8, 1, 256, conv2d_4_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(4, 1, {(stai_ptr) conv2d_4_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_4 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_18 */
  {
      const ai_i8* conv2d_18_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 230656);
    const ai_i8* conv2d_18_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 3012);
    const ai_i32* conv2d_18_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 3524);
    ai_i8* conv2d_18_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 128);
    ai_i16* conv2d_18_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(18, 1, {(stai_ptr) conv2d_18_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_18_t_in_0_ptr_const_s8, conv2d_18_t_in_0_shape_w_const_u16, conv2d_18_t_in_0_shape_h_const_u16, conv2d_18_l_stride_1_const_u16, conv2d_18_l_stride_0_const_u16, conv2d_18_t_in_0_shape_ch_const_u16, conv2d_18_t_weight_0_ptr_const_s8, conv2d_18_t_out_0_shape_ch_const_u16, conv2d_18_t_weight_1_ptr_const_s32, conv2d_18_t_in_0_fmt_zero_const_s8, conv2d_18_t_out_0_fmt_zero_const_s8, conv2d_18_t_in_0_fmt_scale_const_f32, conv2d_18_t_out_0_fmt_scale_const_f32, conv2d_18_t_weight_0_fmt_scale_const_f32, conv2d_18_l_out_ch_format_const_layer_format_type, conv2d_18_t_out_0_ptr_s8, 1, 128, conv2d_18_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(18, 1, {(stai_ptr) conv2d_18_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_18 */
  /* LITE_KERNEL_SECTION BEGIN nl_18_nl */
  {
    
  forward_lite_clip_integer_nl_18_nl(net_ctx);
  }
  /* LITE_KERNEL_SECTION END nl_18_nl */
  /* LITE_KERNEL_SECTION BEGIN conv2d_5 */
  {
      const ai_i8* conv2d_5_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 230656);
    const ai_i8* conv2d_5_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 3588);
    const ai_i32* conv2d_5_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 4100);
    ai_i8* conv2d_5_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 128);
    ai_i16* conv2d_5_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(5, 1, {(stai_ptr) conv2d_5_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_5_t_in_0_ptr_const_s8, conv2d_5_t_in_0_shape_w_const_u16, conv2d_5_t_in_0_shape_h_const_u16, conv2d_5_l_stride_1_const_u16, conv2d_5_l_stride_0_const_u16, conv2d_5_t_in_0_shape_ch_const_u16, conv2d_5_t_weight_0_ptr_const_s8, conv2d_5_t_out_0_shape_ch_const_u16, conv2d_5_t_weight_1_ptr_const_s32, conv2d_5_t_in_0_fmt_zero_const_s8, conv2d_5_t_out_0_fmt_zero_const_s8, conv2d_5_t_in_0_fmt_scale_const_f32, conv2d_5_t_out_0_fmt_scale_const_f32, conv2d_5_t_weight_0_fmt_scale_const_f32, conv2d_5_l_out_ch_format_const_layer_format_type, conv2d_5_t_out_0_ptr_s8, 1, 128, conv2d_5_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(5, 1, {(stai_ptr) conv2d_5_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_5 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_6 */
  {
      const ai_i8* conv2d_6_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 128);
    const ai_i8* conv2d_6_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 4164);
    const ai_i32* conv2d_6_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 4420);
    ai_i8* conv2d_6_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 461056);
    ai_i16* conv2d_6_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(6, 1, {(stai_ptr) conv2d_6_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_6_t_in_0_ptr_const_s8, conv2d_6_t_in_0_shape_w_const_u16, conv2d_6_t_in_0_shape_h_const_u16, conv2d_6_l_stride_1_const_u16, conv2d_6_l_stride_0_const_u16, conv2d_6_t_in_0_shape_ch_const_u16, conv2d_6_t_weight_0_ptr_const_s8, conv2d_6_t_out_0_shape_ch_const_u16, conv2d_6_t_weight_1_ptr_const_s32, conv2d_6_t_in_0_fmt_zero_const_s8, conv2d_6_t_out_0_fmt_zero_const_s8, conv2d_6_t_in_0_fmt_scale_const_f32, conv2d_6_t_out_0_fmt_scale_const_f32, conv2d_6_t_weight_0_fmt_scale_const_f32, conv2d_6_l_out_ch_format_const_layer_format_type, conv2d_6_t_out_0_ptr_s8, 1, 128, conv2d_6_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(6, 1, {(stai_ptr) conv2d_6_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_6 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_7_pad_before */
  {
      const ai_ptr conv2d_7_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 461056);
    ai_ptr conv2d_7_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 453312);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(7, 1, {(stai_ptr) conv2d_7_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_7_pad_before_t_in_0_ptr_const_ptr, conv2d_7_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_7_pad_before_v_pad_constant_value_const_s8), conv2d_7_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_7_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1952), (ai_i32)(1952), (ai_i32)(16), (ai_i32)(16));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(7, 1, {(stai_ptr) conv2d_7_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_7_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_7 */
  {
      const ai_i8* conv2d_7_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 453312);
    const ai_i8* conv2d_7_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 4484);
    const ai_i32* conv2d_7_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 4628);
    ai_i8* conv2d_7_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 451392);
    ai_i16* conv2d_7_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 230528);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(7, 1, {(stai_ptr) conv2d_7_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_7_t_in_0_ptr_const_s8, conv2d_7_t_in_0_shape_w_const_u16, conv2d_7_t_in_0_shape_h_const_u16, conv2d_7_t_in_0_shape_ch_const_u16, conv2d_7_t_weight_0_ptr_const_s8, conv2d_7_l_stride_1_const_u16, conv2d_7_l_stride_0_const_u16, conv2d_7_t_weight_1_ptr_const_s32, conv2d_7_t_in_0_fmt_zero_const_s8, conv2d_7_t_out_0_fmt_zero_const_s8, conv2d_7_t_in_0_fmt_scale_const_f32, conv2d_7_t_out_0_fmt_scale_const_f32, conv2d_7_t_weight_0_fmt_scale_const_f32, conv2d_7_t_out_0_ptr_s8, conv2d_7_t_out_0_shape_w_const_u16, conv2d_7_t_out_0_shape_h_const_u16, 0, 4592, conv2d_7_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(7, 1, {(stai_ptr) conv2d_7_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_7 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_8 */
  {
      const ai_i8* conv2d_8_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 451392);
    const ai_i8* conv2d_8_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 4692);
    const ai_i32* conv2d_8_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 4948);
    ai_i8* conv2d_8_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 449472);
    ai_i16* conv2d_8_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(8, 1, {(stai_ptr) conv2d_8_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_8_t_in_0_ptr_const_s8, conv2d_8_t_in_0_shape_w_const_u16, conv2d_8_t_in_0_shape_h_const_u16, conv2d_8_l_stride_1_const_u16, conv2d_8_l_stride_0_const_u16, conv2d_8_t_in_0_shape_ch_const_u16, conv2d_8_t_weight_0_ptr_const_s8, conv2d_8_t_out_0_shape_ch_const_u16, conv2d_8_t_weight_1_ptr_const_s32, conv2d_8_t_in_0_fmt_zero_const_s8, conv2d_8_t_out_0_fmt_zero_const_s8, conv2d_8_t_in_0_fmt_scale_const_f32, conv2d_8_t_out_0_fmt_scale_const_f32, conv2d_8_t_weight_0_fmt_scale_const_f32, conv2d_8_l_out_ch_format_const_layer_format_type, conv2d_8_t_out_0_ptr_s8, 1, 128, conv2d_8_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(8, 1, {(stai_ptr) conv2d_8_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_8 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_9 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_9(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_9 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_10 */
  {
      const ai_i8* conv2d_10_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 128);
    const ai_i8* conv2d_10_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 5012);
    const ai_i32* conv2d_10_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 5268);
    ai_i8* conv2d_10_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 461056);
    ai_i16* conv2d_10_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(10, 1, {(stai_ptr) conv2d_10_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_10_t_in_0_ptr_const_s8, conv2d_10_t_in_0_shape_w_const_u16, conv2d_10_t_in_0_shape_h_const_u16, conv2d_10_l_stride_1_const_u16, conv2d_10_l_stride_0_const_u16, conv2d_10_t_in_0_shape_ch_const_u16, conv2d_10_t_weight_0_ptr_const_s8, conv2d_10_t_out_0_shape_ch_const_u16, conv2d_10_t_weight_1_ptr_const_s32, conv2d_10_t_in_0_fmt_zero_const_s8, conv2d_10_t_out_0_fmt_zero_const_s8, conv2d_10_t_in_0_fmt_scale_const_f32, conv2d_10_t_out_0_fmt_scale_const_f32, conv2d_10_t_weight_0_fmt_scale_const_f32, conv2d_10_l_out_ch_format_const_layer_format_type, conv2d_10_t_out_0_ptr_s8, 1, 128, conv2d_10_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(10, 1, {(stai_ptr) conv2d_10_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_10 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_11_pad_before */
  {
      const ai_ptr conv2d_11_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 461056);
    ai_ptr conv2d_11_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 453312);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(11, 1, {(stai_ptr) conv2d_11_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_11_pad_before_t_in_0_ptr_const_ptr, conv2d_11_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_11_pad_before_v_pad_constant_value_const_s8), conv2d_11_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_11_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1952), (ai_i32)(1952), (ai_i32)(16), (ai_i32)(16));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(11, 1, {(stai_ptr) conv2d_11_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_11_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_11 */
  {
      const ai_i8* conv2d_11_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 453312);
    const ai_i8* conv2d_11_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 5332);
    const ai_i32* conv2d_11_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 5476);
    ai_i8* conv2d_11_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 451392);
    ai_i16* conv2d_11_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 230528);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(11, 1, {(stai_ptr) conv2d_11_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_11_t_in_0_ptr_const_s8, conv2d_11_t_in_0_shape_w_const_u16, conv2d_11_t_in_0_shape_h_const_u16, conv2d_11_t_in_0_shape_ch_const_u16, conv2d_11_t_weight_0_ptr_const_s8, conv2d_11_l_stride_1_const_u16, conv2d_11_l_stride_0_const_u16, conv2d_11_t_weight_1_ptr_const_s32, conv2d_11_t_in_0_fmt_zero_const_s8, conv2d_11_t_out_0_fmt_zero_const_s8, conv2d_11_t_in_0_fmt_scale_const_f32, conv2d_11_t_out_0_fmt_scale_const_f32, conv2d_11_t_weight_0_fmt_scale_const_f32, conv2d_11_t_out_0_ptr_s8, conv2d_11_t_out_0_shape_w_const_u16, conv2d_11_t_out_0_shape_h_const_u16, 0, 4592, conv2d_11_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(11, 1, {(stai_ptr) conv2d_11_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_11 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_12 */
  {
      const ai_i8* conv2d_12_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 451392);
    const ai_i8* conv2d_12_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 5540);
    const ai_i32* conv2d_12_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 5796);
    ai_i8* conv2d_12_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 449472);
    ai_i16* conv2d_12_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(12, 1, {(stai_ptr) conv2d_12_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_12_t_in_0_ptr_const_s8, conv2d_12_t_in_0_shape_w_const_u16, conv2d_12_t_in_0_shape_h_const_u16, conv2d_12_l_stride_1_const_u16, conv2d_12_l_stride_0_const_u16, conv2d_12_t_in_0_shape_ch_const_u16, conv2d_12_t_weight_0_ptr_const_s8, conv2d_12_t_out_0_shape_ch_const_u16, conv2d_12_t_weight_1_ptr_const_s32, conv2d_12_t_in_0_fmt_zero_const_s8, conv2d_12_t_out_0_fmt_zero_const_s8, conv2d_12_t_in_0_fmt_scale_const_f32, conv2d_12_t_out_0_fmt_scale_const_f32, conv2d_12_t_weight_0_fmt_scale_const_f32, conv2d_12_l_out_ch_format_const_layer_format_type, conv2d_12_t_out_0_ptr_s8, 1, 128, conv2d_12_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(12, 1, {(stai_ptr) conv2d_12_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_12 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_13 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_13(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_13 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_14 */
  {
      const ai_i8* conv2d_14_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 128);
    const ai_i8* conv2d_14_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 5860);
    const ai_i32* conv2d_14_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 6116);
    ai_i8* conv2d_14_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 461056);
    ai_i16* conv2d_14_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(14, 1, {(stai_ptr) conv2d_14_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_14_t_in_0_ptr_const_s8, conv2d_14_t_in_0_shape_w_const_u16, conv2d_14_t_in_0_shape_h_const_u16, conv2d_14_l_stride_1_const_u16, conv2d_14_l_stride_0_const_u16, conv2d_14_t_in_0_shape_ch_const_u16, conv2d_14_t_weight_0_ptr_const_s8, conv2d_14_t_out_0_shape_ch_const_u16, conv2d_14_t_weight_1_ptr_const_s32, conv2d_14_t_in_0_fmt_zero_const_s8, conv2d_14_t_out_0_fmt_zero_const_s8, conv2d_14_t_in_0_fmt_scale_const_f32, conv2d_14_t_out_0_fmt_scale_const_f32, conv2d_14_t_weight_0_fmt_scale_const_f32, conv2d_14_l_out_ch_format_const_layer_format_type, conv2d_14_t_out_0_ptr_s8, 1, 128, conv2d_14_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(14, 1, {(stai_ptr) conv2d_14_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_14 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_15_pad_before */
  {
      const ai_ptr conv2d_15_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 461056);
    ai_ptr conv2d_15_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 453312);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(15, 1, {(stai_ptr) conv2d_15_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_15_pad_before_t_in_0_ptr_const_ptr, conv2d_15_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_15_pad_before_v_pad_constant_value_const_s8), conv2d_15_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_15_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1952), (ai_i32)(1952), (ai_i32)(16), (ai_i32)(16));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(15, 1, {(stai_ptr) conv2d_15_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_15_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_15 */
  {
      const ai_i8* conv2d_15_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 453312);
    const ai_i8* conv2d_15_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 6180);
    const ai_i32* conv2d_15_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 6324);
    ai_i8* conv2d_15_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 451392);
    ai_i16* conv2d_15_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 230528);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(15, 1, {(stai_ptr) conv2d_15_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_15_t_in_0_ptr_const_s8, conv2d_15_t_in_0_shape_w_const_u16, conv2d_15_t_in_0_shape_h_const_u16, conv2d_15_t_in_0_shape_ch_const_u16, conv2d_15_t_weight_0_ptr_const_s8, conv2d_15_l_stride_1_const_u16, conv2d_15_l_stride_0_const_u16, conv2d_15_t_weight_1_ptr_const_s32, conv2d_15_t_in_0_fmt_zero_const_s8, conv2d_15_t_out_0_fmt_zero_const_s8, conv2d_15_t_in_0_fmt_scale_const_f32, conv2d_15_t_out_0_fmt_scale_const_f32, conv2d_15_t_weight_0_fmt_scale_const_f32, conv2d_15_t_out_0_ptr_s8, conv2d_15_t_out_0_shape_w_const_u16, conv2d_15_t_out_0_shape_h_const_u16, 0, 4592, conv2d_15_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(15, 1, {(stai_ptr) conv2d_15_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_15 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_16 */
  {
      const ai_i8* conv2d_16_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 451392);
    const ai_i8* conv2d_16_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 6388);
    const ai_i32* conv2d_16_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 6644);
    ai_i8* conv2d_16_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 449472);
    ai_i16* conv2d_16_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(16, 1, {(stai_ptr) conv2d_16_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_16_t_in_0_ptr_const_s8, conv2d_16_t_in_0_shape_w_const_u16, conv2d_16_t_in_0_shape_h_const_u16, conv2d_16_l_stride_1_const_u16, conv2d_16_l_stride_0_const_u16, conv2d_16_t_in_0_shape_ch_const_u16, conv2d_16_t_weight_0_ptr_const_s8, conv2d_16_t_out_0_shape_ch_const_u16, conv2d_16_t_weight_1_ptr_const_s32, conv2d_16_t_in_0_fmt_zero_const_s8, conv2d_16_t_out_0_fmt_zero_const_s8, conv2d_16_t_in_0_fmt_scale_const_f32, conv2d_16_t_out_0_fmt_scale_const_f32, conv2d_16_t_weight_0_fmt_scale_const_f32, conv2d_16_l_out_ch_format_const_layer_format_type, conv2d_16_t_out_0_ptr_s8, 1, 128, conv2d_16_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(16, 1, {(stai_ptr) conv2d_16_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_16 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_17 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_17(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_17 */
  /* LITE_KERNEL_SECTION BEGIN concat_19 */
  {
    
  forward_lite_concat_concat_19(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_19 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_20 */
  {
      const ai_i8* conv2d_20_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 230528);
    const ai_i8* conv2d_20_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 6708);
    const ai_i32* conv2d_20_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 7732);
    ai_i8* conv2d_20_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 226688);
    ai_i16* conv2d_20_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(20, 1, {(stai_ptr) conv2d_20_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_20_t_in_0_ptr_const_s8, conv2d_20_t_in_0_shape_w_const_u16, conv2d_20_t_in_0_shape_h_const_u16, conv2d_20_l_stride_1_const_u16, conv2d_20_l_stride_0_const_u16, conv2d_20_t_in_0_shape_ch_const_u16, conv2d_20_t_weight_0_ptr_const_s8, conv2d_20_t_out_0_shape_ch_const_u16, conv2d_20_t_weight_1_ptr_const_s32, conv2d_20_t_in_0_fmt_zero_const_s8, conv2d_20_t_out_0_fmt_zero_const_s8, conv2d_20_t_in_0_fmt_scale_const_f32, conv2d_20_t_out_0_fmt_scale_const_f32, conv2d_20_t_weight_0_fmt_scale_const_f32, conv2d_20_l_out_ch_format_const_layer_format_type, conv2d_20_t_out_0_ptr_s8, 1, 256, conv2d_20_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(20, 1, {(stai_ptr) conv2d_20_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_20 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_21_pad_before */
  {
      const ai_ptr conv2d_21_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 226688);
    ai_ptr conv2d_21_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 211200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(21, 1, {(stai_ptr) conv2d_21_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_21_pad_before_t_in_0_ptr_const_ptr, conv2d_21_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_21_pad_before_v_pad_constant_value_const_s8), conv2d_21_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_21_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(0), (ai_i32)(7808), (ai_i32)(0), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(21, 1, {(stai_ptr) conv2d_21_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_21_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_21 */
  {
      const ai_i8* conv2d_21_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 211200);
    const ai_i8* conv2d_21_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 7860);
    const ai_i32* conv2d_21_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 8148);
    ai_i8* conv2d_21_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 4720);
    ai_i16* conv2d_21_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(21, 1, {(stai_ptr) conv2d_21_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_21_t_in_0_ptr_const_s8, conv2d_21_t_in_0_shape_w_const_u16, conv2d_21_t_in_0_shape_h_const_u16, conv2d_21_t_in_0_shape_ch_const_u16, conv2d_21_t_weight_0_ptr_const_s8, conv2d_21_l_stride_1_const_u16, conv2d_21_l_stride_0_const_u16, conv2d_21_t_weight_1_ptr_const_s32, conv2d_21_t_in_0_fmt_zero_const_s8, conv2d_21_t_out_0_fmt_zero_const_s8, conv2d_21_t_in_0_fmt_scale_const_f32, conv2d_21_t_out_0_fmt_scale_const_f32, conv2d_21_t_weight_0_fmt_scale_const_f32, conv2d_21_t_out_0_ptr_s8, conv2d_21_t_out_0_shape_w_const_u16, conv2d_21_t_out_0_shape_h_const_u16, 0, 4720, conv2d_21_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(21, 1, {(stai_ptr) conv2d_21_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_21 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_22 */
  {
      const ai_i8* conv2d_22_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 4720);
    const ai_i8* conv2d_22_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 8276);
    const ai_i32* conv2d_22_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 10324);
    ai_i8* conv2d_22_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 119920);
    ai_i16* conv2d_22_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(22, 1, {(stai_ptr) conv2d_22_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_22_t_in_0_ptr_const_s8, conv2d_22_t_in_0_shape_w_const_u16, conv2d_22_t_in_0_shape_h_const_u16, conv2d_22_l_stride_1_const_u16, conv2d_22_l_stride_0_const_u16, conv2d_22_t_in_0_shape_ch_const_u16, conv2d_22_t_weight_0_ptr_const_s8, conv2d_22_t_out_0_shape_ch_const_u16, conv2d_22_t_weight_1_ptr_const_s32, conv2d_22_t_in_0_fmt_zero_const_s8, conv2d_22_t_out_0_fmt_zero_const_s8, conv2d_22_t_in_0_fmt_scale_const_f32, conv2d_22_t_out_0_fmt_scale_const_f32, conv2d_22_t_weight_0_fmt_scale_const_f32, conv2d_22_l_out_ch_format_const_layer_format_type, conv2d_22_t_out_0_ptr_s8, 1, 512, conv2d_22_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(22, 1, {(stai_ptr) conv2d_22_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_22 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_60 */
  {
      const ai_i8* conv2d_60_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 119920);
    const ai_i8* conv2d_60_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 10580);
    const ai_i32* conv2d_60_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 12628);
    ai_i8* conv2d_60_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 256);
    ai_i16* conv2d_60_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(60, 1, {(stai_ptr) conv2d_60_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_60_t_in_0_ptr_const_s8, conv2d_60_t_in_0_shape_w_const_u16, conv2d_60_t_in_0_shape_h_const_u16, conv2d_60_l_stride_1_const_u16, conv2d_60_l_stride_0_const_u16, conv2d_60_t_in_0_shape_ch_const_u16, conv2d_60_t_weight_0_ptr_const_s8, conv2d_60_t_out_0_shape_ch_const_u16, conv2d_60_t_weight_1_ptr_const_s32, conv2d_60_t_in_0_fmt_zero_const_s8, conv2d_60_t_out_0_fmt_zero_const_s8, conv2d_60_t_in_0_fmt_scale_const_f32, conv2d_60_t_out_0_fmt_scale_const_f32, conv2d_60_t_weight_0_fmt_scale_const_f32, conv2d_60_l_out_ch_format_const_layer_format_type, conv2d_60_t_out_0_ptr_s8, 1, 256, conv2d_60_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(60, 1, {(stai_ptr) conv2d_60_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_60 */
  /* LITE_KERNEL_SECTION BEGIN nl_60_nl */
  {
    
  forward_lite_clip_integer_nl_60_nl(net_ctx);
  }
  /* LITE_KERNEL_SECTION END nl_60_nl */
  /* LITE_KERNEL_SECTION BEGIN conv2d_23 */
  {
      const ai_i8* conv2d_23_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 119920);
    const ai_i8* conv2d_23_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 12756);
    const ai_i32* conv2d_23_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 14804);
    ai_i8* conv2d_23_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 256);
    ai_i16* conv2d_23_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(23, 1, {(stai_ptr) conv2d_23_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_23_t_in_0_ptr_const_s8, conv2d_23_t_in_0_shape_w_const_u16, conv2d_23_t_in_0_shape_h_const_u16, conv2d_23_l_stride_1_const_u16, conv2d_23_l_stride_0_const_u16, conv2d_23_t_in_0_shape_ch_const_u16, conv2d_23_t_weight_0_ptr_const_s8, conv2d_23_t_out_0_shape_ch_const_u16, conv2d_23_t_weight_1_ptr_const_s32, conv2d_23_t_in_0_fmt_zero_const_s8, conv2d_23_t_out_0_fmt_zero_const_s8, conv2d_23_t_in_0_fmt_scale_const_f32, conv2d_23_t_out_0_fmt_scale_const_f32, conv2d_23_t_weight_0_fmt_scale_const_f32, conv2d_23_l_out_ch_format_const_layer_format_type, conv2d_23_t_out_0_ptr_s8, 1, 256, conv2d_23_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(23, 1, {(stai_ptr) conv2d_23_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_23 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_24 */
  {
      const ai_i8* conv2d_24_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 256);
    const ai_i8* conv2d_24_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 14932);
    const ai_i32* conv2d_24_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 15956);
    ai_i8* conv2d_24_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115456);
    ai_i16* conv2d_24_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(24, 1, {(stai_ptr) conv2d_24_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_24_t_in_0_ptr_const_s8, conv2d_24_t_in_0_shape_w_const_u16, conv2d_24_t_in_0_shape_h_const_u16, conv2d_24_l_stride_1_const_u16, conv2d_24_l_stride_0_const_u16, conv2d_24_t_in_0_shape_ch_const_u16, conv2d_24_t_weight_0_ptr_const_s8, conv2d_24_t_out_0_shape_ch_const_u16, conv2d_24_t_weight_1_ptr_const_s32, conv2d_24_t_in_0_fmt_zero_const_s8, conv2d_24_t_out_0_fmt_zero_const_s8, conv2d_24_t_in_0_fmt_scale_const_f32, conv2d_24_t_out_0_fmt_scale_const_f32, conv2d_24_t_weight_0_fmt_scale_const_f32, conv2d_24_l_out_ch_format_const_layer_format_type, conv2d_24_t_out_0_ptr_s8, 1, 256, conv2d_24_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(24, 1, {(stai_ptr) conv2d_24_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_24 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_25_pad_before */
  {
      const ai_ptr conv2d_25_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 115456);
    ai_ptr conv2d_25_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 465520);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(25, 1, {(stai_ptr) conv2d_25_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_25_pad_before_t_in_0_ptr_const_ptr, conv2d_25_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_25_pad_before_v_pad_constant_value_const_s8), conv2d_25_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_25_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(25, 1, {(stai_ptr) conv2d_25_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_25_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_25 */
  {
      const ai_i8* conv2d_25_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    const ai_i8* conv2d_25_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 16084);
    const ai_i32* conv2d_25_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 16372);
    ai_i8* conv2d_25_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 120176);
    ai_i16* conv2d_25_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115456);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(25, 1, {(stai_ptr) conv2d_25_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_25_t_in_0_ptr_const_s8, conv2d_25_t_in_0_shape_w_const_u16, conv2d_25_t_in_0_shape_h_const_u16, conv2d_25_t_in_0_shape_ch_const_u16, conv2d_25_t_weight_0_ptr_const_s8, conv2d_25_l_stride_1_const_u16, conv2d_25_l_stride_0_const_u16, conv2d_25_t_weight_1_ptr_const_s32, conv2d_25_t_in_0_fmt_zero_const_s8, conv2d_25_t_out_0_fmt_zero_const_s8, conv2d_25_t_in_0_fmt_scale_const_f32, conv2d_25_t_out_0_fmt_scale_const_f32, conv2d_25_t_weight_0_fmt_scale_const_f32, conv2d_25_t_out_0_ptr_s8, conv2d_25_t_out_0_shape_w_const_u16, conv2d_25_t_out_0_shape_h_const_u16, 0, 4720, conv2d_25_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(25, 1, {(stai_ptr) conv2d_25_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_25 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_26 */
  {
      const ai_i8* conv2d_26_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 120176);
    const ai_i8* conv2d_26_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 16500);
    const ai_i32* conv2d_26_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 17524);
    ai_i8* conv2d_26_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    ai_i16* conv2d_26_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(26, 1, {(stai_ptr) conv2d_26_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_26_t_in_0_ptr_const_s8, conv2d_26_t_in_0_shape_w_const_u16, conv2d_26_t_in_0_shape_h_const_u16, conv2d_26_l_stride_1_const_u16, conv2d_26_l_stride_0_const_u16, conv2d_26_t_in_0_shape_ch_const_u16, conv2d_26_t_weight_0_ptr_const_s8, conv2d_26_t_out_0_shape_ch_const_u16, conv2d_26_t_weight_1_ptr_const_s32, conv2d_26_t_in_0_fmt_zero_const_s8, conv2d_26_t_out_0_fmt_zero_const_s8, conv2d_26_t_in_0_fmt_scale_const_f32, conv2d_26_t_out_0_fmt_scale_const_f32, conv2d_26_t_weight_0_fmt_scale_const_f32, conv2d_26_l_out_ch_format_const_layer_format_type, conv2d_26_t_out_0_ptr_s8, 1, 256, conv2d_26_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(26, 1, {(stai_ptr) conv2d_26_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_26 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_27 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_27(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_27 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_28 */
  {
      const ai_i8* conv2d_28_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 115456);
    const ai_i8* conv2d_28_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 17652);
    const ai_i32* conv2d_28_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 18676);
    ai_i8* conv2d_28_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 256);
    ai_i16* conv2d_28_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(28, 1, {(stai_ptr) conv2d_28_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_28_t_in_0_ptr_const_s8, conv2d_28_t_in_0_shape_w_const_u16, conv2d_28_t_in_0_shape_h_const_u16, conv2d_28_l_stride_1_const_u16, conv2d_28_l_stride_0_const_u16, conv2d_28_t_in_0_shape_ch_const_u16, conv2d_28_t_weight_0_ptr_const_s8, conv2d_28_t_out_0_shape_ch_const_u16, conv2d_28_t_weight_1_ptr_const_s32, conv2d_28_t_in_0_fmt_zero_const_s8, conv2d_28_t_out_0_fmt_zero_const_s8, conv2d_28_t_in_0_fmt_scale_const_f32, conv2d_28_t_out_0_fmt_scale_const_f32, conv2d_28_t_weight_0_fmt_scale_const_f32, conv2d_28_l_out_ch_format_const_layer_format_type, conv2d_28_t_out_0_ptr_s8, 1, 256, conv2d_28_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(28, 1, {(stai_ptr) conv2d_28_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_28 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_29_pad_before */
  {
      const ai_ptr conv2d_29_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 256);
    ai_ptr conv2d_29_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 465520);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(29, 1, {(stai_ptr) conv2d_29_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_29_pad_before_t_in_0_ptr_const_ptr, conv2d_29_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_29_pad_before_v_pad_constant_value_const_s8), conv2d_29_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_29_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(29, 1, {(stai_ptr) conv2d_29_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_29_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_29 */
  {
      const ai_i8* conv2d_29_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    const ai_i8* conv2d_29_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 18804);
    const ai_i32* conv2d_29_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 19092);
    ai_i8* conv2d_29_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 230656);
    ai_i16* conv2d_29_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(29, 1, {(stai_ptr) conv2d_29_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_29_t_in_0_ptr_const_s8, conv2d_29_t_in_0_shape_w_const_u16, conv2d_29_t_in_0_shape_h_const_u16, conv2d_29_t_in_0_shape_ch_const_u16, conv2d_29_t_weight_0_ptr_const_s8, conv2d_29_l_stride_1_const_u16, conv2d_29_l_stride_0_const_u16, conv2d_29_t_weight_1_ptr_const_s32, conv2d_29_t_in_0_fmt_zero_const_s8, conv2d_29_t_out_0_fmt_zero_const_s8, conv2d_29_t_in_0_fmt_scale_const_f32, conv2d_29_t_out_0_fmt_scale_const_f32, conv2d_29_t_weight_0_fmt_scale_const_f32, conv2d_29_t_out_0_ptr_s8, conv2d_29_t_out_0_shape_w_const_u16, conv2d_29_t_out_0_shape_h_const_u16, 0, 4720, conv2d_29_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(29, 1, {(stai_ptr) conv2d_29_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_29 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_30 */
  {
      const ai_i8* conv2d_30_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 230656);
    const ai_i8* conv2d_30_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 19220);
    const ai_i32* conv2d_30_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 20244);
    ai_i8* conv2d_30_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 256);
    ai_i16* conv2d_30_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(30, 1, {(stai_ptr) conv2d_30_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_30_t_in_0_ptr_const_s8, conv2d_30_t_in_0_shape_w_const_u16, conv2d_30_t_in_0_shape_h_const_u16, conv2d_30_l_stride_1_const_u16, conv2d_30_l_stride_0_const_u16, conv2d_30_t_in_0_shape_ch_const_u16, conv2d_30_t_weight_0_ptr_const_s8, conv2d_30_t_out_0_shape_ch_const_u16, conv2d_30_t_weight_1_ptr_const_s32, conv2d_30_t_in_0_fmt_zero_const_s8, conv2d_30_t_out_0_fmt_zero_const_s8, conv2d_30_t_in_0_fmt_scale_const_f32, conv2d_30_t_out_0_fmt_scale_const_f32, conv2d_30_t_weight_0_fmt_scale_const_f32, conv2d_30_l_out_ch_format_const_layer_format_type, conv2d_30_t_out_0_ptr_s8, 1, 256, conv2d_30_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(30, 1, {(stai_ptr) conv2d_30_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_30 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_31 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_31(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_31 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_32 */
  {
      const ai_i8* conv2d_32_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 230656);
    const ai_i8* conv2d_32_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 20372);
    const ai_i32* conv2d_32_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 21396);
    ai_i8* conv2d_32_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 256);
    ai_i16* conv2d_32_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(32, 1, {(stai_ptr) conv2d_32_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_32_t_in_0_ptr_const_s8, conv2d_32_t_in_0_shape_w_const_u16, conv2d_32_t_in_0_shape_h_const_u16, conv2d_32_l_stride_1_const_u16, conv2d_32_l_stride_0_const_u16, conv2d_32_t_in_0_shape_ch_const_u16, conv2d_32_t_weight_0_ptr_const_s8, conv2d_32_t_out_0_shape_ch_const_u16, conv2d_32_t_weight_1_ptr_const_s32, conv2d_32_t_in_0_fmt_zero_const_s8, conv2d_32_t_out_0_fmt_zero_const_s8, conv2d_32_t_in_0_fmt_scale_const_f32, conv2d_32_t_out_0_fmt_scale_const_f32, conv2d_32_t_weight_0_fmt_scale_const_f32, conv2d_32_l_out_ch_format_const_layer_format_type, conv2d_32_t_out_0_ptr_s8, 1, 256, conv2d_32_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(32, 1, {(stai_ptr) conv2d_32_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_32 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_33_pad_before */
  {
      const ai_ptr conv2d_33_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 256);
    ai_ptr conv2d_33_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 465520);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(33, 1, {(stai_ptr) conv2d_33_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_33_pad_before_t_in_0_ptr_const_ptr, conv2d_33_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_33_pad_before_v_pad_constant_value_const_s8), conv2d_33_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_33_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(33, 1, {(stai_ptr) conv2d_33_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_33_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_33 */
  {
      const ai_i8* conv2d_33_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    const ai_i8* conv2d_33_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 21524);
    const ai_i32* conv2d_33_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 21812);
    ai_i8* conv2d_33_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 4720);
    ai_i16* conv2d_33_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(33, 1, {(stai_ptr) conv2d_33_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_33_t_in_0_ptr_const_s8, conv2d_33_t_in_0_shape_w_const_u16, conv2d_33_t_in_0_shape_h_const_u16, conv2d_33_t_in_0_shape_ch_const_u16, conv2d_33_t_weight_0_ptr_const_s8, conv2d_33_l_stride_1_const_u16, conv2d_33_l_stride_0_const_u16, conv2d_33_t_weight_1_ptr_const_s32, conv2d_33_t_in_0_fmt_zero_const_s8, conv2d_33_t_out_0_fmt_zero_const_s8, conv2d_33_t_in_0_fmt_scale_const_f32, conv2d_33_t_out_0_fmt_scale_const_f32, conv2d_33_t_weight_0_fmt_scale_const_f32, conv2d_33_t_out_0_ptr_s8, conv2d_33_t_out_0_shape_w_const_u16, conv2d_33_t_out_0_shape_h_const_u16, 0, 4720, conv2d_33_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(33, 1, {(stai_ptr) conv2d_33_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_33 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_34 */
  {
      const ai_i8* conv2d_34_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 4720);
    const ai_i8* conv2d_34_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 21940);
    const ai_i32* conv2d_34_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 22964);
    ai_i8* conv2d_34_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    ai_i16* conv2d_34_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(34, 1, {(stai_ptr) conv2d_34_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_34_t_in_0_ptr_const_s8, conv2d_34_t_in_0_shape_w_const_u16, conv2d_34_t_in_0_shape_h_const_u16, conv2d_34_l_stride_1_const_u16, conv2d_34_l_stride_0_const_u16, conv2d_34_t_in_0_shape_ch_const_u16, conv2d_34_t_weight_0_ptr_const_s8, conv2d_34_t_out_0_shape_ch_const_u16, conv2d_34_t_weight_1_ptr_const_s32, conv2d_34_t_in_0_fmt_zero_const_s8, conv2d_34_t_out_0_fmt_zero_const_s8, conv2d_34_t_in_0_fmt_scale_const_f32, conv2d_34_t_out_0_fmt_scale_const_f32, conv2d_34_t_weight_0_fmt_scale_const_f32, conv2d_34_l_out_ch_format_const_layer_format_type, conv2d_34_t_out_0_ptr_s8, 1, 256, conv2d_34_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(34, 1, {(stai_ptr) conv2d_34_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_34 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_35 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_35(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_35 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_36 */
  {
      const ai_i8* conv2d_36_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_36_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 23092);
    const ai_i32* conv2d_36_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 24116);
    ai_i8* conv2d_36_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115456);
    ai_i16* conv2d_36_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(36, 1, {(stai_ptr) conv2d_36_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_36_t_in_0_ptr_const_s8, conv2d_36_t_in_0_shape_w_const_u16, conv2d_36_t_in_0_shape_h_const_u16, conv2d_36_l_stride_1_const_u16, conv2d_36_l_stride_0_const_u16, conv2d_36_t_in_0_shape_ch_const_u16, conv2d_36_t_weight_0_ptr_const_s8, conv2d_36_t_out_0_shape_ch_const_u16, conv2d_36_t_weight_1_ptr_const_s32, conv2d_36_t_in_0_fmt_zero_const_s8, conv2d_36_t_out_0_fmt_zero_const_s8, conv2d_36_t_in_0_fmt_scale_const_f32, conv2d_36_t_out_0_fmt_scale_const_f32, conv2d_36_t_weight_0_fmt_scale_const_f32, conv2d_36_l_out_ch_format_const_layer_format_type, conv2d_36_t_out_0_ptr_s8, 1, 256, conv2d_36_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(36, 1, {(stai_ptr) conv2d_36_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_36 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_37_pad_before */
  {
      const ai_ptr conv2d_37_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 115456);
    ai_ptr conv2d_37_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 465520);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(37, 1, {(stai_ptr) conv2d_37_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_37_pad_before_t_in_0_ptr_const_ptr, conv2d_37_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_37_pad_before_v_pad_constant_value_const_s8), conv2d_37_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_37_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(37, 1, {(stai_ptr) conv2d_37_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_37_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_37 */
  {
      const ai_i8* conv2d_37_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    const ai_i8* conv2d_37_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 24244);
    const ai_i32* conv2d_37_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 24532);
    ai_i8* conv2d_37_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 119920);
    ai_i16* conv2d_37_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(37, 1, {(stai_ptr) conv2d_37_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_37_t_in_0_ptr_const_s8, conv2d_37_t_in_0_shape_w_const_u16, conv2d_37_t_in_0_shape_h_const_u16, conv2d_37_t_in_0_shape_ch_const_u16, conv2d_37_t_weight_0_ptr_const_s8, conv2d_37_l_stride_1_const_u16, conv2d_37_l_stride_0_const_u16, conv2d_37_t_weight_1_ptr_const_s32, conv2d_37_t_in_0_fmt_zero_const_s8, conv2d_37_t_out_0_fmt_zero_const_s8, conv2d_37_t_in_0_fmt_scale_const_f32, conv2d_37_t_out_0_fmt_scale_const_f32, conv2d_37_t_weight_0_fmt_scale_const_f32, conv2d_37_t_out_0_ptr_s8, conv2d_37_t_out_0_shape_w_const_u16, conv2d_37_t_out_0_shape_h_const_u16, 0, 4720, conv2d_37_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(37, 1, {(stai_ptr) conv2d_37_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_37 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_38 */
  {
      const ai_i8* conv2d_38_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 119920);
    const ai_i8* conv2d_38_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 24660);
    const ai_i32* conv2d_38_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 25684);
    ai_i8* conv2d_38_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 235120);
    ai_i16* conv2d_38_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(38, 1, {(stai_ptr) conv2d_38_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_38_t_in_0_ptr_const_s8, conv2d_38_t_in_0_shape_w_const_u16, conv2d_38_t_in_0_shape_h_const_u16, conv2d_38_l_stride_1_const_u16, conv2d_38_l_stride_0_const_u16, conv2d_38_t_in_0_shape_ch_const_u16, conv2d_38_t_weight_0_ptr_const_s8, conv2d_38_t_out_0_shape_ch_const_u16, conv2d_38_t_weight_1_ptr_const_s32, conv2d_38_t_in_0_fmt_zero_const_s8, conv2d_38_t_out_0_fmt_zero_const_s8, conv2d_38_t_in_0_fmt_scale_const_f32, conv2d_38_t_out_0_fmt_scale_const_f32, conv2d_38_t_weight_0_fmt_scale_const_f32, conv2d_38_l_out_ch_format_const_layer_format_type, conv2d_38_t_out_0_ptr_s8, 1, 256, conv2d_38_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(38, 1, {(stai_ptr) conv2d_38_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_38 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_39 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_39(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_39 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_40 */
  {
      const ai_i8* conv2d_40_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    const ai_i8* conv2d_40_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 25812);
    const ai_i32* conv2d_40_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 26836);
    ai_i8* conv2d_40_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 230400);
    ai_i16* conv2d_40_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(40, 1, {(stai_ptr) conv2d_40_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_40_t_in_0_ptr_const_s8, conv2d_40_t_in_0_shape_w_const_u16, conv2d_40_t_in_0_shape_h_const_u16, conv2d_40_l_stride_1_const_u16, conv2d_40_l_stride_0_const_u16, conv2d_40_t_in_0_shape_ch_const_u16, conv2d_40_t_weight_0_ptr_const_s8, conv2d_40_t_out_0_shape_ch_const_u16, conv2d_40_t_weight_1_ptr_const_s32, conv2d_40_t_in_0_fmt_zero_const_s8, conv2d_40_t_out_0_fmt_zero_const_s8, conv2d_40_t_in_0_fmt_scale_const_f32, conv2d_40_t_out_0_fmt_scale_const_f32, conv2d_40_t_weight_0_fmt_scale_const_f32, conv2d_40_l_out_ch_format_const_layer_format_type, conv2d_40_t_out_0_ptr_s8, 1, 256, conv2d_40_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(40, 1, {(stai_ptr) conv2d_40_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_40 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_41_pad_before */
  {
      const ai_ptr conv2d_41_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 230400);
    ai_ptr conv2d_41_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 465520);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(41, 1, {(stai_ptr) conv2d_41_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_41_pad_before_t_in_0_ptr_const_ptr, conv2d_41_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_41_pad_before_v_pad_constant_value_const_s8), conv2d_41_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_41_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(41, 1, {(stai_ptr) conv2d_41_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_41_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_41 */
  {
      const ai_i8* conv2d_41_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    const ai_i8* conv2d_41_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 26964);
    const ai_i32* conv2d_41_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 27252);
    ai_i8* conv2d_41_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 230400);
    ai_i16* conv2d_41_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(41, 1, {(stai_ptr) conv2d_41_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_41_t_in_0_ptr_const_s8, conv2d_41_t_in_0_shape_w_const_u16, conv2d_41_t_in_0_shape_h_const_u16, conv2d_41_t_in_0_shape_ch_const_u16, conv2d_41_t_weight_0_ptr_const_s8, conv2d_41_l_stride_1_const_u16, conv2d_41_l_stride_0_const_u16, conv2d_41_t_weight_1_ptr_const_s32, conv2d_41_t_in_0_fmt_zero_const_s8, conv2d_41_t_out_0_fmt_zero_const_s8, conv2d_41_t_in_0_fmt_scale_const_f32, conv2d_41_t_out_0_fmt_scale_const_f32, conv2d_41_t_weight_0_fmt_scale_const_f32, conv2d_41_t_out_0_ptr_s8, conv2d_41_t_out_0_shape_w_const_u16, conv2d_41_t_out_0_shape_h_const_u16, 0, 4720, conv2d_41_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(41, 1, {(stai_ptr) conv2d_41_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_41 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_42 */
  {
      const ai_i8* conv2d_42_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 230400);
    const ai_i8* conv2d_42_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 27380);
    const ai_i32* conv2d_42_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 28404);
    ai_i8* conv2d_42_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    ai_i16* conv2d_42_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(42, 1, {(stai_ptr) conv2d_42_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_42_t_in_0_ptr_const_s8, conv2d_42_t_in_0_shape_w_const_u16, conv2d_42_t_in_0_shape_h_const_u16, conv2d_42_l_stride_1_const_u16, conv2d_42_l_stride_0_const_u16, conv2d_42_t_in_0_shape_ch_const_u16, conv2d_42_t_weight_0_ptr_const_s8, conv2d_42_t_out_0_shape_ch_const_u16, conv2d_42_t_weight_1_ptr_const_s32, conv2d_42_t_in_0_fmt_zero_const_s8, conv2d_42_t_out_0_fmt_zero_const_s8, conv2d_42_t_in_0_fmt_scale_const_f32, conv2d_42_t_out_0_fmt_scale_const_f32, conv2d_42_t_weight_0_fmt_scale_const_f32, conv2d_42_l_out_ch_format_const_layer_format_type, conv2d_42_t_out_0_ptr_s8, 1, 256, conv2d_42_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(42, 1, {(stai_ptr) conv2d_42_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_42 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_43 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_43(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_43 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_44 */
  {
      const ai_i8* conv2d_44_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_44_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 28532);
    const ai_i32* conv2d_44_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 29556);
    ai_i8* conv2d_44_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115456);
    ai_i16* conv2d_44_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(44, 1, {(stai_ptr) conv2d_44_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_44_t_in_0_ptr_const_s8, conv2d_44_t_in_0_shape_w_const_u16, conv2d_44_t_in_0_shape_h_const_u16, conv2d_44_l_stride_1_const_u16, conv2d_44_l_stride_0_const_u16, conv2d_44_t_in_0_shape_ch_const_u16, conv2d_44_t_weight_0_ptr_const_s8, conv2d_44_t_out_0_shape_ch_const_u16, conv2d_44_t_weight_1_ptr_const_s32, conv2d_44_t_in_0_fmt_zero_const_s8, conv2d_44_t_out_0_fmt_zero_const_s8, conv2d_44_t_in_0_fmt_scale_const_f32, conv2d_44_t_out_0_fmt_scale_const_f32, conv2d_44_t_weight_0_fmt_scale_const_f32, conv2d_44_l_out_ch_format_const_layer_format_type, conv2d_44_t_out_0_ptr_s8, 1, 256, conv2d_44_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(44, 1, {(stai_ptr) conv2d_44_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_44 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_45_pad_before */
  {
      const ai_ptr conv2d_45_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 115456);
    ai_ptr conv2d_45_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 465520);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(45, 1, {(stai_ptr) conv2d_45_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_45_pad_before_t_in_0_ptr_const_ptr, conv2d_45_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_45_pad_before_v_pad_constant_value_const_s8), conv2d_45_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_45_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(45, 1, {(stai_ptr) conv2d_45_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_45_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_45 */
  {
      const ai_i8* conv2d_45_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    const ai_i8* conv2d_45_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 29684);
    const ai_i32* conv2d_45_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 29972);
    ai_i8* conv2d_45_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 119920);
    ai_i16* conv2d_45_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(45, 1, {(stai_ptr) conv2d_45_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_45_t_in_0_ptr_const_s8, conv2d_45_t_in_0_shape_w_const_u16, conv2d_45_t_in_0_shape_h_const_u16, conv2d_45_t_in_0_shape_ch_const_u16, conv2d_45_t_weight_0_ptr_const_s8, conv2d_45_l_stride_1_const_u16, conv2d_45_l_stride_0_const_u16, conv2d_45_t_weight_1_ptr_const_s32, conv2d_45_t_in_0_fmt_zero_const_s8, conv2d_45_t_out_0_fmt_zero_const_s8, conv2d_45_t_in_0_fmt_scale_const_f32, conv2d_45_t_out_0_fmt_scale_const_f32, conv2d_45_t_weight_0_fmt_scale_const_f32, conv2d_45_t_out_0_ptr_s8, conv2d_45_t_out_0_shape_w_const_u16, conv2d_45_t_out_0_shape_h_const_u16, 0, 4720, conv2d_45_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(45, 1, {(stai_ptr) conv2d_45_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_45 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_46 */
  {
      const ai_i8* conv2d_46_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 119920);
    const ai_i8* conv2d_46_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 30100);
    const ai_i32* conv2d_46_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 31124);
    ai_i8* conv2d_46_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 235120);
    ai_i16* conv2d_46_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(46, 1, {(stai_ptr) conv2d_46_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_46_t_in_0_ptr_const_s8, conv2d_46_t_in_0_shape_w_const_u16, conv2d_46_t_in_0_shape_h_const_u16, conv2d_46_l_stride_1_const_u16, conv2d_46_l_stride_0_const_u16, conv2d_46_t_in_0_shape_ch_const_u16, conv2d_46_t_weight_0_ptr_const_s8, conv2d_46_t_out_0_shape_ch_const_u16, conv2d_46_t_weight_1_ptr_const_s32, conv2d_46_t_in_0_fmt_zero_const_s8, conv2d_46_t_out_0_fmt_zero_const_s8, conv2d_46_t_in_0_fmt_scale_const_f32, conv2d_46_t_out_0_fmt_scale_const_f32, conv2d_46_t_weight_0_fmt_scale_const_f32, conv2d_46_l_out_ch_format_const_layer_format_type, conv2d_46_t_out_0_ptr_s8, 1, 256, conv2d_46_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(46, 1, {(stai_ptr) conv2d_46_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_46 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_47 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_47(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_47 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_48 */
  {
      const ai_i8* conv2d_48_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    const ai_i8* conv2d_48_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 31252);
    const ai_i32* conv2d_48_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 32276);
    ai_i8* conv2d_48_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 230400);
    ai_i16* conv2d_48_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(48, 1, {(stai_ptr) conv2d_48_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_48_t_in_0_ptr_const_s8, conv2d_48_t_in_0_shape_w_const_u16, conv2d_48_t_in_0_shape_h_const_u16, conv2d_48_l_stride_1_const_u16, conv2d_48_l_stride_0_const_u16, conv2d_48_t_in_0_shape_ch_const_u16, conv2d_48_t_weight_0_ptr_const_s8, conv2d_48_t_out_0_shape_ch_const_u16, conv2d_48_t_weight_1_ptr_const_s32, conv2d_48_t_in_0_fmt_zero_const_s8, conv2d_48_t_out_0_fmt_zero_const_s8, conv2d_48_t_in_0_fmt_scale_const_f32, conv2d_48_t_out_0_fmt_scale_const_f32, conv2d_48_t_weight_0_fmt_scale_const_f32, conv2d_48_l_out_ch_format_const_layer_format_type, conv2d_48_t_out_0_ptr_s8, 1, 256, conv2d_48_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(48, 1, {(stai_ptr) conv2d_48_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_48 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_49_pad_before */
  {
      const ai_ptr conv2d_49_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 230400);
    ai_ptr conv2d_49_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 465520);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(49, 1, {(stai_ptr) conv2d_49_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_49_pad_before_t_in_0_ptr_const_ptr, conv2d_49_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_49_pad_before_v_pad_constant_value_const_s8), conv2d_49_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_49_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(49, 1, {(stai_ptr) conv2d_49_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_49_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_49 */
  {
      const ai_i8* conv2d_49_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    const ai_i8* conv2d_49_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 32404);
    const ai_i32* conv2d_49_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 32692);
    ai_i8* conv2d_49_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 230400);
    ai_i16* conv2d_49_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(49, 1, {(stai_ptr) conv2d_49_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_49_t_in_0_ptr_const_s8, conv2d_49_t_in_0_shape_w_const_u16, conv2d_49_t_in_0_shape_h_const_u16, conv2d_49_t_in_0_shape_ch_const_u16, conv2d_49_t_weight_0_ptr_const_s8, conv2d_49_l_stride_1_const_u16, conv2d_49_l_stride_0_const_u16, conv2d_49_t_weight_1_ptr_const_s32, conv2d_49_t_in_0_fmt_zero_const_s8, conv2d_49_t_out_0_fmt_zero_const_s8, conv2d_49_t_in_0_fmt_scale_const_f32, conv2d_49_t_out_0_fmt_scale_const_f32, conv2d_49_t_weight_0_fmt_scale_const_f32, conv2d_49_t_out_0_ptr_s8, conv2d_49_t_out_0_shape_w_const_u16, conv2d_49_t_out_0_shape_h_const_u16, 0, 4720, conv2d_49_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(49, 1, {(stai_ptr) conv2d_49_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_49 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_50 */
  {
      const ai_i8* conv2d_50_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 230400);
    const ai_i8* conv2d_50_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 32820);
    const ai_i32* conv2d_50_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 33844);
    ai_i8* conv2d_50_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    ai_i16* conv2d_50_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(50, 1, {(stai_ptr) conv2d_50_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_50_t_in_0_ptr_const_s8, conv2d_50_t_in_0_shape_w_const_u16, conv2d_50_t_in_0_shape_h_const_u16, conv2d_50_l_stride_1_const_u16, conv2d_50_l_stride_0_const_u16, conv2d_50_t_in_0_shape_ch_const_u16, conv2d_50_t_weight_0_ptr_const_s8, conv2d_50_t_out_0_shape_ch_const_u16, conv2d_50_t_weight_1_ptr_const_s32, conv2d_50_t_in_0_fmt_zero_const_s8, conv2d_50_t_out_0_fmt_zero_const_s8, conv2d_50_t_in_0_fmt_scale_const_f32, conv2d_50_t_out_0_fmt_scale_const_f32, conv2d_50_t_weight_0_fmt_scale_const_f32, conv2d_50_l_out_ch_format_const_layer_format_type, conv2d_50_t_out_0_ptr_s8, 1, 256, conv2d_50_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(50, 1, {(stai_ptr) conv2d_50_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_50 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_51 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_51(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_51 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_52 */
  {
      const ai_i8* conv2d_52_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_52_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 33972);
    const ai_i32* conv2d_52_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 34996);
    ai_i8* conv2d_52_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115456);
    ai_i16* conv2d_52_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(52, 1, {(stai_ptr) conv2d_52_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_52_t_in_0_ptr_const_s8, conv2d_52_t_in_0_shape_w_const_u16, conv2d_52_t_in_0_shape_h_const_u16, conv2d_52_l_stride_1_const_u16, conv2d_52_l_stride_0_const_u16, conv2d_52_t_in_0_shape_ch_const_u16, conv2d_52_t_weight_0_ptr_const_s8, conv2d_52_t_out_0_shape_ch_const_u16, conv2d_52_t_weight_1_ptr_const_s32, conv2d_52_t_in_0_fmt_zero_const_s8, conv2d_52_t_out_0_fmt_zero_const_s8, conv2d_52_t_in_0_fmt_scale_const_f32, conv2d_52_t_out_0_fmt_scale_const_f32, conv2d_52_t_weight_0_fmt_scale_const_f32, conv2d_52_l_out_ch_format_const_layer_format_type, conv2d_52_t_out_0_ptr_s8, 1, 256, conv2d_52_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(52, 1, {(stai_ptr) conv2d_52_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_52 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_53_pad_before */
  {
      const ai_ptr conv2d_53_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 115456);
    ai_ptr conv2d_53_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 465520);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(53, 1, {(stai_ptr) conv2d_53_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_53_pad_before_t_in_0_ptr_const_ptr, conv2d_53_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_53_pad_before_v_pad_constant_value_const_s8), conv2d_53_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_53_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(53, 1, {(stai_ptr) conv2d_53_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_53_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_53 */
  {
      const ai_i8* conv2d_53_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    const ai_i8* conv2d_53_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 35124);
    const ai_i32* conv2d_53_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 35412);
    ai_i8* conv2d_53_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 119920);
    ai_i16* conv2d_53_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(53, 1, {(stai_ptr) conv2d_53_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_53_t_in_0_ptr_const_s8, conv2d_53_t_in_0_shape_w_const_u16, conv2d_53_t_in_0_shape_h_const_u16, conv2d_53_t_in_0_shape_ch_const_u16, conv2d_53_t_weight_0_ptr_const_s8, conv2d_53_l_stride_1_const_u16, conv2d_53_l_stride_0_const_u16, conv2d_53_t_weight_1_ptr_const_s32, conv2d_53_t_in_0_fmt_zero_const_s8, conv2d_53_t_out_0_fmt_zero_const_s8, conv2d_53_t_in_0_fmt_scale_const_f32, conv2d_53_t_out_0_fmt_scale_const_f32, conv2d_53_t_weight_0_fmt_scale_const_f32, conv2d_53_t_out_0_ptr_s8, conv2d_53_t_out_0_shape_w_const_u16, conv2d_53_t_out_0_shape_h_const_u16, 0, 4720, conv2d_53_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(53, 1, {(stai_ptr) conv2d_53_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_53 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_54 */
  {
      const ai_i8* conv2d_54_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 119920);
    const ai_i8* conv2d_54_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 35540);
    const ai_i32* conv2d_54_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 36564);
    ai_i8* conv2d_54_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 235120);
    ai_i16* conv2d_54_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 115200);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(54, 1, {(stai_ptr) conv2d_54_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_54_t_in_0_ptr_const_s8, conv2d_54_t_in_0_shape_w_const_u16, conv2d_54_t_in_0_shape_h_const_u16, conv2d_54_l_stride_1_const_u16, conv2d_54_l_stride_0_const_u16, conv2d_54_t_in_0_shape_ch_const_u16, conv2d_54_t_weight_0_ptr_const_s8, conv2d_54_t_out_0_shape_ch_const_u16, conv2d_54_t_weight_1_ptr_const_s32, conv2d_54_t_in_0_fmt_zero_const_s8, conv2d_54_t_out_0_fmt_zero_const_s8, conv2d_54_t_in_0_fmt_scale_const_f32, conv2d_54_t_out_0_fmt_scale_const_f32, conv2d_54_t_weight_0_fmt_scale_const_f32, conv2d_54_l_out_ch_format_const_layer_format_type, conv2d_54_t_out_0_ptr_s8, 1, 256, conv2d_54_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(54, 1, {(stai_ptr) conv2d_54_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_54 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_55 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_55(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_55 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_56 */
  {
      const ai_i8* conv2d_56_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    const ai_i8* conv2d_56_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 36692);
    const ai_i32* conv2d_56_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 37716);
    ai_i8* conv2d_56_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 230400);
    ai_i16* conv2d_56_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(56, 1, {(stai_ptr) conv2d_56_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_56_t_in_0_ptr_const_s8, conv2d_56_t_in_0_shape_w_const_u16, conv2d_56_t_in_0_shape_h_const_u16, conv2d_56_l_stride_1_const_u16, conv2d_56_l_stride_0_const_u16, conv2d_56_t_in_0_shape_ch_const_u16, conv2d_56_t_weight_0_ptr_const_s8, conv2d_56_t_out_0_shape_ch_const_u16, conv2d_56_t_weight_1_ptr_const_s32, conv2d_56_t_in_0_fmt_zero_const_s8, conv2d_56_t_out_0_fmt_zero_const_s8, conv2d_56_t_in_0_fmt_scale_const_f32, conv2d_56_t_out_0_fmt_scale_const_f32, conv2d_56_t_weight_0_fmt_scale_const_f32, conv2d_56_l_out_ch_format_const_layer_format_type, conv2d_56_t_out_0_ptr_s8, 1, 256, conv2d_56_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(56, 1, {(stai_ptr) conv2d_56_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_56 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_57_pad_before */
  {
      const ai_ptr conv2d_57_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 230400);
    ai_ptr conv2d_57_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 465520);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(57, 1, {(stai_ptr) conv2d_57_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_57_pad_before_t_in_0_ptr_const_ptr, conv2d_57_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_57_pad_before_v_pad_constant_value_const_s8), conv2d_57_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_57_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(57, 1, {(stai_ptr) conv2d_57_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_57_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_57 */
  {
      const ai_i8* conv2d_57_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    const ai_i8* conv2d_57_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 37844);
    const ai_i32* conv2d_57_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 38132);
    ai_i8* conv2d_57_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 230400);
    ai_i16* conv2d_57_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(57, 1, {(stai_ptr) conv2d_57_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_57_t_in_0_ptr_const_s8, conv2d_57_t_in_0_shape_w_const_u16, conv2d_57_t_in_0_shape_h_const_u16, conv2d_57_t_in_0_shape_ch_const_u16, conv2d_57_t_weight_0_ptr_const_s8, conv2d_57_l_stride_1_const_u16, conv2d_57_l_stride_0_const_u16, conv2d_57_t_weight_1_ptr_const_s32, conv2d_57_t_in_0_fmt_zero_const_s8, conv2d_57_t_out_0_fmt_zero_const_s8, conv2d_57_t_in_0_fmt_scale_const_f32, conv2d_57_t_out_0_fmt_scale_const_f32, conv2d_57_t_weight_0_fmt_scale_const_f32, conv2d_57_t_out_0_ptr_s8, conv2d_57_t_out_0_shape_w_const_u16, conv2d_57_t_out_0_shape_h_const_u16, 0, 4720, conv2d_57_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(57, 1, {(stai_ptr) conv2d_57_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_57 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_58 */
  {
      const ai_i8* conv2d_58_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 230400);
    const ai_i8* conv2d_58_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 38260);
    const ai_i32* conv2d_58_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 39284);
    ai_i8* conv2d_58_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 465520);
    ai_i16* conv2d_58_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(58, 1, {(stai_ptr) conv2d_58_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_58_t_in_0_ptr_const_s8, conv2d_58_t_in_0_shape_w_const_u16, conv2d_58_t_in_0_shape_h_const_u16, conv2d_58_l_stride_1_const_u16, conv2d_58_l_stride_0_const_u16, conv2d_58_t_in_0_shape_ch_const_u16, conv2d_58_t_weight_0_ptr_const_s8, conv2d_58_t_out_0_shape_ch_const_u16, conv2d_58_t_weight_1_ptr_const_s32, conv2d_58_t_in_0_fmt_zero_const_s8, conv2d_58_t_out_0_fmt_zero_const_s8, conv2d_58_t_in_0_fmt_scale_const_f32, conv2d_58_t_out_0_fmt_scale_const_f32, conv2d_58_t_weight_0_fmt_scale_const_f32, conv2d_58_l_out_ch_format_const_layer_format_type, conv2d_58_t_out_0_ptr_s8, 1, 256, conv2d_58_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(58, 1, {(stai_ptr) conv2d_58_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_58 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_59 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_59(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_59 */
  /* LITE_KERNEL_SECTION BEGIN concat_61 */
  {
    
  forward_lite_concat_concat_61(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_61 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_62 */
  {
      const ai_i8* conv2d_62_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    const ai_i8* conv2d_62_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 39412);
    const ai_i32* conv2d_62_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 43508);
    ai_i8* conv2d_62_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    ai_i16* conv2d_62_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(62, 1, {(stai_ptr) conv2d_62_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_62_t_in_0_ptr_const_s8, conv2d_62_t_in_0_shape_w_const_u16, conv2d_62_t_in_0_shape_h_const_u16, conv2d_62_l_stride_1_const_u16, conv2d_62_l_stride_0_const_u16, conv2d_62_t_in_0_shape_ch_const_u16, conv2d_62_t_weight_0_ptr_const_s8, conv2d_62_t_out_0_shape_ch_const_u16, conv2d_62_t_weight_1_ptr_const_s32, conv2d_62_t_in_0_fmt_zero_const_s8, conv2d_62_t_out_0_fmt_zero_const_s8, conv2d_62_t_in_0_fmt_scale_const_f32, conv2d_62_t_out_0_fmt_scale_const_f32, conv2d_62_t_weight_0_fmt_scale_const_f32, conv2d_62_l_out_ch_format_const_layer_format_type, conv2d_62_t_out_0_ptr_s8, 1, 512, conv2d_62_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(62, 1, {(stai_ptr) conv2d_62_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_62 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_63_pad_before */
  {
      const ai_ptr conv2d_63_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 345600);
    ai_ptr conv2d_63_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(63, 1, {(stai_ptr) conv2d_63_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_63_pad_before_t_in_0_ptr_const_ptr, conv2d_63_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_63_pad_before_v_pad_constant_value_const_s8), conv2d_63_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_63_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(0), (ai_i32)(7936), (ai_i32)(0), (ai_i32)(128));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(63, 1, {(stai_ptr) conv2d_63_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_63_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_63 */
  {
      const ai_i8* conv2d_63_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_63_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 43764);
    const ai_i32* conv2d_63_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 44340);
    ai_i8* conv2d_63_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 250992);
    ai_i16* conv2d_63_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 246016);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(63, 1, {(stai_ptr) conv2d_63_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_63_t_in_0_ptr_const_s8, conv2d_63_t_in_0_shape_w_const_u16, conv2d_63_t_in_0_shape_h_const_u16, conv2d_63_t_in_0_shape_ch_const_u16, conv2d_63_t_weight_0_ptr_const_s8, conv2d_63_l_stride_1_const_u16, conv2d_63_l_stride_0_const_u16, conv2d_63_t_weight_1_ptr_const_s32, conv2d_63_t_in_0_fmt_zero_const_s8, conv2d_63_t_out_0_fmt_zero_const_s8, conv2d_63_t_in_0_fmt_scale_const_f32, conv2d_63_t_out_0_fmt_scale_const_f32, conv2d_63_t_weight_0_fmt_scale_const_f32, conv2d_63_t_out_0_ptr_s8, conv2d_63_t_out_0_shape_w_const_u16, conv2d_63_t_out_0_shape_h_const_u16, 0, 4976, conv2d_63_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(63, 1, {(stai_ptr) conv2d_63_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_63 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_64 */
  {
      const ai_i8* conv2d_64_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 250992);
    const ai_i8* conv2d_64_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 44596);
    const ai_i32* conv2d_64_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 52788);
    ai_i8* conv2d_64_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 1024);
    ai_i16* conv2d_64_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(64, 1, {(stai_ptr) conv2d_64_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_64_t_in_0_ptr_const_s8, conv2d_64_t_in_0_shape_w_const_u16, conv2d_64_t_in_0_shape_h_const_u16, conv2d_64_l_stride_1_const_u16, conv2d_64_l_stride_0_const_u16, conv2d_64_t_in_0_shape_ch_const_u16, conv2d_64_t_weight_0_ptr_const_s8, conv2d_64_t_out_0_shape_ch_const_u16, conv2d_64_t_weight_1_ptr_const_s32, conv2d_64_t_in_0_fmt_zero_const_s8, conv2d_64_t_out_0_fmt_zero_const_s8, conv2d_64_t_in_0_fmt_scale_const_f32, conv2d_64_t_out_0_fmt_scale_const_f32, conv2d_64_t_weight_0_fmt_scale_const_f32, conv2d_64_l_out_ch_format_const_layer_format_type, conv2d_64_t_out_0_ptr_s8, 1, 1024, conv2d_64_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(64, 1, {(stai_ptr) conv2d_64_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_64 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_102 */
  {
      const ai_i8* conv2d_102_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 1024);
    const ai_i8* conv2d_102_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 53300);
    const ai_i32* conv2d_102_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 61492);
    ai_i8* conv2d_102_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 116224);
    ai_i16* conv2d_102_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(102, 1, {(stai_ptr) conv2d_102_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_102_t_in_0_ptr_const_s8, conv2d_102_t_in_0_shape_w_const_u16, conv2d_102_t_in_0_shape_h_const_u16, conv2d_102_l_stride_1_const_u16, conv2d_102_l_stride_0_const_u16, conv2d_102_t_in_0_shape_ch_const_u16, conv2d_102_t_weight_0_ptr_const_s8, conv2d_102_t_out_0_shape_ch_const_u16, conv2d_102_t_weight_1_ptr_const_s32, conv2d_102_t_in_0_fmt_zero_const_s8, conv2d_102_t_out_0_fmt_zero_const_s8, conv2d_102_t_in_0_fmt_scale_const_f32, conv2d_102_t_out_0_fmt_scale_const_f32, conv2d_102_t_weight_0_fmt_scale_const_f32, conv2d_102_l_out_ch_format_const_layer_format_type, conv2d_102_t_out_0_ptr_s8, 1, 512, conv2d_102_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(102, 1, {(stai_ptr) conv2d_102_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_102 */
  /* LITE_KERNEL_SECTION BEGIN nl_102_nl */
  {
    
  forward_lite_clip_integer_nl_102_nl(net_ctx);
  }
  /* LITE_KERNEL_SECTION END nl_102_nl */
  /* LITE_KERNEL_SECTION BEGIN conv2d_65 */
  {
      const ai_i8* conv2d_65_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 1024);
    const ai_i8* conv2d_65_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 61748);
    const ai_i32* conv2d_65_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 69940);
    ai_i8* conv2d_65_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 116224);
    ai_i16* conv2d_65_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(65, 1, {(stai_ptr) conv2d_65_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_65_t_in_0_ptr_const_s8, conv2d_65_t_in_0_shape_w_const_u16, conv2d_65_t_in_0_shape_h_const_u16, conv2d_65_l_stride_1_const_u16, conv2d_65_l_stride_0_const_u16, conv2d_65_t_in_0_shape_ch_const_u16, conv2d_65_t_weight_0_ptr_const_s8, conv2d_65_t_out_0_shape_ch_const_u16, conv2d_65_t_weight_1_ptr_const_s32, conv2d_65_t_in_0_fmt_zero_const_s8, conv2d_65_t_out_0_fmt_zero_const_s8, conv2d_65_t_in_0_fmt_scale_const_f32, conv2d_65_t_out_0_fmt_scale_const_f32, conv2d_65_t_weight_0_fmt_scale_const_f32, conv2d_65_l_out_ch_format_const_layer_format_type, conv2d_65_t_out_0_ptr_s8, 1, 512, conv2d_65_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(65, 1, {(stai_ptr) conv2d_65_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_65 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_66 */
  {
      const ai_i8* conv2d_66_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 116224);
    const ai_i8* conv2d_66_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 70196);
    const ai_i32* conv2d_66_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 74292);
    ai_i8* conv2d_66_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 512);
    ai_i16* conv2d_66_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(66, 1, {(stai_ptr) conv2d_66_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_66_t_in_0_ptr_const_s8, conv2d_66_t_in_0_shape_w_const_u16, conv2d_66_t_in_0_shape_h_const_u16, conv2d_66_l_stride_1_const_u16, conv2d_66_l_stride_0_const_u16, conv2d_66_t_in_0_shape_ch_const_u16, conv2d_66_t_weight_0_ptr_const_s8, conv2d_66_t_out_0_shape_ch_const_u16, conv2d_66_t_weight_1_ptr_const_s32, conv2d_66_t_in_0_fmt_zero_const_s8, conv2d_66_t_out_0_fmt_zero_const_s8, conv2d_66_t_in_0_fmt_scale_const_f32, conv2d_66_t_out_0_fmt_scale_const_f32, conv2d_66_t_weight_0_fmt_scale_const_f32, conv2d_66_l_out_ch_format_const_layer_format_type, conv2d_66_t_out_0_ptr_s8, 1, 512, conv2d_66_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(66, 1, {(stai_ptr) conv2d_66_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_66 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_67_pad_before */
  {
      const ai_ptr conv2d_67_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 512);
    ai_ptr conv2d_67_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 231424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(67, 1, {(stai_ptr) conv2d_67_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_67_pad_before_t_in_0_ptr_const_ptr, conv2d_67_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_67_pad_before_v_pad_constant_value_const_s8), conv2d_67_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_67_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(67, 1, {(stai_ptr) conv2d_67_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_67_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_67 */
  {
      const ai_i8* conv2d_67_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    const ai_i8* conv2d_67_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 74548);
    const ai_i32* conv2d_67_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 75124);
    ai_i8* conv2d_67_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 4976);
    ai_i16* conv2d_67_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(67, 1, {(stai_ptr) conv2d_67_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_67_t_in_0_ptr_const_s8, conv2d_67_t_in_0_shape_w_const_u16, conv2d_67_t_in_0_shape_h_const_u16, conv2d_67_t_in_0_shape_ch_const_u16, conv2d_67_t_weight_0_ptr_const_s8, conv2d_67_l_stride_1_const_u16, conv2d_67_l_stride_0_const_u16, conv2d_67_t_weight_1_ptr_const_s32, conv2d_67_t_in_0_fmt_zero_const_s8, conv2d_67_t_out_0_fmt_zero_const_s8, conv2d_67_t_in_0_fmt_scale_const_f32, conv2d_67_t_out_0_fmt_scale_const_f32, conv2d_67_t_weight_0_fmt_scale_const_f32, conv2d_67_t_out_0_ptr_s8, conv2d_67_t_out_0_shape_w_const_u16, conv2d_67_t_out_0_shape_h_const_u16, 0, 4976, conv2d_67_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(67, 1, {(stai_ptr) conv2d_67_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_67 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_68 */
  {
      const ai_i8* conv2d_68_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 4976);
    const ai_i8* conv2d_68_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 75380);
    const ai_i32* conv2d_68_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 79476);
    ai_i8* conv2d_68_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    ai_i16* conv2d_68_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(68, 1, {(stai_ptr) conv2d_68_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_68_t_in_0_ptr_const_s8, conv2d_68_t_in_0_shape_w_const_u16, conv2d_68_t_in_0_shape_h_const_u16, conv2d_68_l_stride_1_const_u16, conv2d_68_l_stride_0_const_u16, conv2d_68_t_in_0_shape_ch_const_u16, conv2d_68_t_weight_0_ptr_const_s8, conv2d_68_t_out_0_shape_ch_const_u16, conv2d_68_t_weight_1_ptr_const_s32, conv2d_68_t_in_0_fmt_zero_const_s8, conv2d_68_t_out_0_fmt_zero_const_s8, conv2d_68_t_in_0_fmt_scale_const_f32, conv2d_68_t_out_0_fmt_scale_const_f32, conv2d_68_t_weight_0_fmt_scale_const_f32, conv2d_68_l_out_ch_format_const_layer_format_type, conv2d_68_t_out_0_ptr_s8, 1, 512, conv2d_68_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(68, 1, {(stai_ptr) conv2d_68_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_68 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_69 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_69(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_69 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_70 */
  {
      const ai_i8* conv2d_70_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_70_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 79732);
    const ai_i32* conv2d_70_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 83828);
    ai_i8* conv2d_70_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 58112);
    ai_i16* conv2d_70_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(70, 1, {(stai_ptr) conv2d_70_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_70_t_in_0_ptr_const_s8, conv2d_70_t_in_0_shape_w_const_u16, conv2d_70_t_in_0_shape_h_const_u16, conv2d_70_l_stride_1_const_u16, conv2d_70_l_stride_0_const_u16, conv2d_70_t_in_0_shape_ch_const_u16, conv2d_70_t_weight_0_ptr_const_s8, conv2d_70_t_out_0_shape_ch_const_u16, conv2d_70_t_weight_1_ptr_const_s32, conv2d_70_t_in_0_fmt_zero_const_s8, conv2d_70_t_out_0_fmt_zero_const_s8, conv2d_70_t_in_0_fmt_scale_const_f32, conv2d_70_t_out_0_fmt_scale_const_f32, conv2d_70_t_weight_0_fmt_scale_const_f32, conv2d_70_l_out_ch_format_const_layer_format_type, conv2d_70_t_out_0_ptr_s8, 1, 512, conv2d_70_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(70, 1, {(stai_ptr) conv2d_70_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_70 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_71_pad_before */
  {
      const ai_ptr conv2d_71_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 58112);
    ai_ptr conv2d_71_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 231424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(71, 1, {(stai_ptr) conv2d_71_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_71_pad_before_t_in_0_ptr_const_ptr, conv2d_71_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_71_pad_before_v_pad_constant_value_const_s8), conv2d_71_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_71_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(71, 1, {(stai_ptr) conv2d_71_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_71_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_71 */
  {
      const ai_i8* conv2d_71_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    const ai_i8* conv2d_71_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 84084);
    const ai_i32* conv2d_71_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 84660);
    ai_i8* conv2d_71_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 62576);
    ai_i16* conv2d_71_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(71, 1, {(stai_ptr) conv2d_71_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_71_t_in_0_ptr_const_s8, conv2d_71_t_in_0_shape_w_const_u16, conv2d_71_t_in_0_shape_h_const_u16, conv2d_71_t_in_0_shape_ch_const_u16, conv2d_71_t_weight_0_ptr_const_s8, conv2d_71_l_stride_1_const_u16, conv2d_71_l_stride_0_const_u16, conv2d_71_t_weight_1_ptr_const_s32, conv2d_71_t_in_0_fmt_zero_const_s8, conv2d_71_t_out_0_fmt_zero_const_s8, conv2d_71_t_in_0_fmt_scale_const_f32, conv2d_71_t_out_0_fmt_scale_const_f32, conv2d_71_t_weight_0_fmt_scale_const_f32, conv2d_71_t_out_0_ptr_s8, conv2d_71_t_out_0_shape_w_const_u16, conv2d_71_t_out_0_shape_h_const_u16, 0, 4976, conv2d_71_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(71, 1, {(stai_ptr) conv2d_71_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_71 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_72 */
  {
      const ai_i8* conv2d_72_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 62576);
    const ai_i8* conv2d_72_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 84916);
    const ai_i32* conv2d_72_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 89012);
    ai_i8* conv2d_72_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    ai_i16* conv2d_72_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(72, 1, {(stai_ptr) conv2d_72_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_72_t_in_0_ptr_const_s8, conv2d_72_t_in_0_shape_w_const_u16, conv2d_72_t_in_0_shape_h_const_u16, conv2d_72_l_stride_1_const_u16, conv2d_72_l_stride_0_const_u16, conv2d_72_t_in_0_shape_ch_const_u16, conv2d_72_t_weight_0_ptr_const_s8, conv2d_72_t_out_0_shape_ch_const_u16, conv2d_72_t_weight_1_ptr_const_s32, conv2d_72_t_in_0_fmt_zero_const_s8, conv2d_72_t_out_0_fmt_zero_const_s8, conv2d_72_t_in_0_fmt_scale_const_f32, conv2d_72_t_out_0_fmt_scale_const_f32, conv2d_72_t_weight_0_fmt_scale_const_f32, conv2d_72_l_out_ch_format_const_layer_format_type, conv2d_72_t_out_0_ptr_s8, 1, 512, conv2d_72_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(72, 1, {(stai_ptr) conv2d_72_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_72 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_73 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_73(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_73 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_74 */
  {
      const ai_i8* conv2d_74_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 57600);
    const ai_i8* conv2d_74_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 89268);
    const ai_i32* conv2d_74_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 93364);
    ai_i8* conv2d_74_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    ai_i16* conv2d_74_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(74, 1, {(stai_ptr) conv2d_74_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_74_t_in_0_ptr_const_s8, conv2d_74_t_in_0_shape_w_const_u16, conv2d_74_t_in_0_shape_h_const_u16, conv2d_74_l_stride_1_const_u16, conv2d_74_l_stride_0_const_u16, conv2d_74_t_in_0_shape_ch_const_u16, conv2d_74_t_weight_0_ptr_const_s8, conv2d_74_t_out_0_shape_ch_const_u16, conv2d_74_t_weight_1_ptr_const_s32, conv2d_74_t_in_0_fmt_zero_const_s8, conv2d_74_t_out_0_fmt_zero_const_s8, conv2d_74_t_in_0_fmt_scale_const_f32, conv2d_74_t_out_0_fmt_scale_const_f32, conv2d_74_t_weight_0_fmt_scale_const_f32, conv2d_74_l_out_ch_format_const_layer_format_type, conv2d_74_t_out_0_ptr_s8, 1, 512, conv2d_74_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(74, 1, {(stai_ptr) conv2d_74_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_74 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_75_pad_before */
  {
      const ai_ptr conv2d_75_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 115200);
    ai_ptr conv2d_75_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 231424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(75, 1, {(stai_ptr) conv2d_75_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_75_pad_before_t_in_0_ptr_const_ptr, conv2d_75_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_75_pad_before_v_pad_constant_value_const_s8), conv2d_75_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_75_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(75, 1, {(stai_ptr) conv2d_75_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_75_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_75 */
  {
      const ai_i8* conv2d_75_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    const ai_i8* conv2d_75_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 93620);
    const ai_i32* conv2d_75_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 94196);
    ai_i8* conv2d_75_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    ai_i16* conv2d_75_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(75, 1, {(stai_ptr) conv2d_75_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_75_t_in_0_ptr_const_s8, conv2d_75_t_in_0_shape_w_const_u16, conv2d_75_t_in_0_shape_h_const_u16, conv2d_75_t_in_0_shape_ch_const_u16, conv2d_75_t_weight_0_ptr_const_s8, conv2d_75_l_stride_1_const_u16, conv2d_75_l_stride_0_const_u16, conv2d_75_t_weight_1_ptr_const_s32, conv2d_75_t_in_0_fmt_zero_const_s8, conv2d_75_t_out_0_fmt_zero_const_s8, conv2d_75_t_in_0_fmt_scale_const_f32, conv2d_75_t_out_0_fmt_scale_const_f32, conv2d_75_t_weight_0_fmt_scale_const_f32, conv2d_75_t_out_0_ptr_s8, conv2d_75_t_out_0_shape_w_const_u16, conv2d_75_t_out_0_shape_h_const_u16, 0, 4976, conv2d_75_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(75, 1, {(stai_ptr) conv2d_75_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_75 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_76 */
  {
      const ai_i8* conv2d_76_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    const ai_i8* conv2d_76_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 94452);
    const ai_i32* conv2d_76_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 98548);
    ai_i8* conv2d_76_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    ai_i16* conv2d_76_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(76, 1, {(stai_ptr) conv2d_76_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_76_t_in_0_ptr_const_s8, conv2d_76_t_in_0_shape_w_const_u16, conv2d_76_t_in_0_shape_h_const_u16, conv2d_76_l_stride_1_const_u16, conv2d_76_l_stride_0_const_u16, conv2d_76_t_in_0_shape_ch_const_u16, conv2d_76_t_weight_0_ptr_const_s8, conv2d_76_t_out_0_shape_ch_const_u16, conv2d_76_t_weight_1_ptr_const_s32, conv2d_76_t_in_0_fmt_zero_const_s8, conv2d_76_t_out_0_fmt_zero_const_s8, conv2d_76_t_in_0_fmt_scale_const_f32, conv2d_76_t_out_0_fmt_scale_const_f32, conv2d_76_t_weight_0_fmt_scale_const_f32, conv2d_76_l_out_ch_format_const_layer_format_type, conv2d_76_t_out_0_ptr_s8, 1, 512, conv2d_76_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(76, 1, {(stai_ptr) conv2d_76_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_76 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_77 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_77(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_77 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_78 */
  {
      const ai_i8* conv2d_78_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_78_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 98804);
    const ai_i32* conv2d_78_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 102900);
    ai_i8* conv2d_78_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 58112);
    ai_i16* conv2d_78_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(78, 1, {(stai_ptr) conv2d_78_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_78_t_in_0_ptr_const_s8, conv2d_78_t_in_0_shape_w_const_u16, conv2d_78_t_in_0_shape_h_const_u16, conv2d_78_l_stride_1_const_u16, conv2d_78_l_stride_0_const_u16, conv2d_78_t_in_0_shape_ch_const_u16, conv2d_78_t_weight_0_ptr_const_s8, conv2d_78_t_out_0_shape_ch_const_u16, conv2d_78_t_weight_1_ptr_const_s32, conv2d_78_t_in_0_fmt_zero_const_s8, conv2d_78_t_out_0_fmt_zero_const_s8, conv2d_78_t_in_0_fmt_scale_const_f32, conv2d_78_t_out_0_fmt_scale_const_f32, conv2d_78_t_weight_0_fmt_scale_const_f32, conv2d_78_l_out_ch_format_const_layer_format_type, conv2d_78_t_out_0_ptr_s8, 1, 512, conv2d_78_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(78, 1, {(stai_ptr) conv2d_78_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_78 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_79_pad_before */
  {
      const ai_ptr conv2d_79_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 58112);
    ai_ptr conv2d_79_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 231424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(79, 1, {(stai_ptr) conv2d_79_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_79_pad_before_t_in_0_ptr_const_ptr, conv2d_79_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_79_pad_before_v_pad_constant_value_const_s8), conv2d_79_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_79_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(79, 1, {(stai_ptr) conv2d_79_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_79_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_79 */
  {
      const ai_i8* conv2d_79_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    const ai_i8* conv2d_79_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 103156);
    const ai_i32* conv2d_79_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 103732);
    ai_i8* conv2d_79_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 62576);
    ai_i16* conv2d_79_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(79, 1, {(stai_ptr) conv2d_79_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_79_t_in_0_ptr_const_s8, conv2d_79_t_in_0_shape_w_const_u16, conv2d_79_t_in_0_shape_h_const_u16, conv2d_79_t_in_0_shape_ch_const_u16, conv2d_79_t_weight_0_ptr_const_s8, conv2d_79_l_stride_1_const_u16, conv2d_79_l_stride_0_const_u16, conv2d_79_t_weight_1_ptr_const_s32, conv2d_79_t_in_0_fmt_zero_const_s8, conv2d_79_t_out_0_fmt_zero_const_s8, conv2d_79_t_in_0_fmt_scale_const_f32, conv2d_79_t_out_0_fmt_scale_const_f32, conv2d_79_t_weight_0_fmt_scale_const_f32, conv2d_79_t_out_0_ptr_s8, conv2d_79_t_out_0_shape_w_const_u16, conv2d_79_t_out_0_shape_h_const_u16, 0, 4976, conv2d_79_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(79, 1, {(stai_ptr) conv2d_79_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_79 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_80 */
  {
      const ai_i8* conv2d_80_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 62576);
    const ai_i8* conv2d_80_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 103988);
    const ai_i32* conv2d_80_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 108084);
    ai_i8* conv2d_80_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    ai_i16* conv2d_80_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(80, 1, {(stai_ptr) conv2d_80_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_80_t_in_0_ptr_const_s8, conv2d_80_t_in_0_shape_w_const_u16, conv2d_80_t_in_0_shape_h_const_u16, conv2d_80_l_stride_1_const_u16, conv2d_80_l_stride_0_const_u16, conv2d_80_t_in_0_shape_ch_const_u16, conv2d_80_t_weight_0_ptr_const_s8, conv2d_80_t_out_0_shape_ch_const_u16, conv2d_80_t_weight_1_ptr_const_s32, conv2d_80_t_in_0_fmt_zero_const_s8, conv2d_80_t_out_0_fmt_zero_const_s8, conv2d_80_t_in_0_fmt_scale_const_f32, conv2d_80_t_out_0_fmt_scale_const_f32, conv2d_80_t_weight_0_fmt_scale_const_f32, conv2d_80_l_out_ch_format_const_layer_format_type, conv2d_80_t_out_0_ptr_s8, 1, 512, conv2d_80_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(80, 1, {(stai_ptr) conv2d_80_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_80 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_81 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_81(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_81 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_82 */
  {
      const ai_i8* conv2d_82_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 57600);
    const ai_i8* conv2d_82_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 108340);
    const ai_i32* conv2d_82_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 112436);
    ai_i8* conv2d_82_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    ai_i16* conv2d_82_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(82, 1, {(stai_ptr) conv2d_82_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_82_t_in_0_ptr_const_s8, conv2d_82_t_in_0_shape_w_const_u16, conv2d_82_t_in_0_shape_h_const_u16, conv2d_82_l_stride_1_const_u16, conv2d_82_l_stride_0_const_u16, conv2d_82_t_in_0_shape_ch_const_u16, conv2d_82_t_weight_0_ptr_const_s8, conv2d_82_t_out_0_shape_ch_const_u16, conv2d_82_t_weight_1_ptr_const_s32, conv2d_82_t_in_0_fmt_zero_const_s8, conv2d_82_t_out_0_fmt_zero_const_s8, conv2d_82_t_in_0_fmt_scale_const_f32, conv2d_82_t_out_0_fmt_scale_const_f32, conv2d_82_t_weight_0_fmt_scale_const_f32, conv2d_82_l_out_ch_format_const_layer_format_type, conv2d_82_t_out_0_ptr_s8, 1, 512, conv2d_82_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(82, 1, {(stai_ptr) conv2d_82_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_82 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_83_pad_before */
  {
      const ai_ptr conv2d_83_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 115200);
    ai_ptr conv2d_83_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 231424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(83, 1, {(stai_ptr) conv2d_83_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_83_pad_before_t_in_0_ptr_const_ptr, conv2d_83_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_83_pad_before_v_pad_constant_value_const_s8), conv2d_83_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_83_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(83, 1, {(stai_ptr) conv2d_83_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_83_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_83 */
  {
      const ai_i8* conv2d_83_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    const ai_i8* conv2d_83_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 112692);
    const ai_i32* conv2d_83_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 113268);
    ai_i8* conv2d_83_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    ai_i16* conv2d_83_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(83, 1, {(stai_ptr) conv2d_83_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_83_t_in_0_ptr_const_s8, conv2d_83_t_in_0_shape_w_const_u16, conv2d_83_t_in_0_shape_h_const_u16, conv2d_83_t_in_0_shape_ch_const_u16, conv2d_83_t_weight_0_ptr_const_s8, conv2d_83_l_stride_1_const_u16, conv2d_83_l_stride_0_const_u16, conv2d_83_t_weight_1_ptr_const_s32, conv2d_83_t_in_0_fmt_zero_const_s8, conv2d_83_t_out_0_fmt_zero_const_s8, conv2d_83_t_in_0_fmt_scale_const_f32, conv2d_83_t_out_0_fmt_scale_const_f32, conv2d_83_t_weight_0_fmt_scale_const_f32, conv2d_83_t_out_0_ptr_s8, conv2d_83_t_out_0_shape_w_const_u16, conv2d_83_t_out_0_shape_h_const_u16, 0, 4976, conv2d_83_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(83, 1, {(stai_ptr) conv2d_83_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_83 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_84 */
  {
      const ai_i8* conv2d_84_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    const ai_i8* conv2d_84_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 113524);
    const ai_i32* conv2d_84_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 117620);
    ai_i8* conv2d_84_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    ai_i16* conv2d_84_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(84, 1, {(stai_ptr) conv2d_84_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_84_t_in_0_ptr_const_s8, conv2d_84_t_in_0_shape_w_const_u16, conv2d_84_t_in_0_shape_h_const_u16, conv2d_84_l_stride_1_const_u16, conv2d_84_l_stride_0_const_u16, conv2d_84_t_in_0_shape_ch_const_u16, conv2d_84_t_weight_0_ptr_const_s8, conv2d_84_t_out_0_shape_ch_const_u16, conv2d_84_t_weight_1_ptr_const_s32, conv2d_84_t_in_0_fmt_zero_const_s8, conv2d_84_t_out_0_fmt_zero_const_s8, conv2d_84_t_in_0_fmt_scale_const_f32, conv2d_84_t_out_0_fmt_scale_const_f32, conv2d_84_t_weight_0_fmt_scale_const_f32, conv2d_84_l_out_ch_format_const_layer_format_type, conv2d_84_t_out_0_ptr_s8, 1, 512, conv2d_84_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(84, 1, {(stai_ptr) conv2d_84_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_84 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_85 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_85(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_85 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_86 */
  {
      const ai_i8* conv2d_86_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_86_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 117876);
    const ai_i32* conv2d_86_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 121972);
    ai_i8* conv2d_86_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 58112);
    ai_i16* conv2d_86_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(86, 1, {(stai_ptr) conv2d_86_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_86_t_in_0_ptr_const_s8, conv2d_86_t_in_0_shape_w_const_u16, conv2d_86_t_in_0_shape_h_const_u16, conv2d_86_l_stride_1_const_u16, conv2d_86_l_stride_0_const_u16, conv2d_86_t_in_0_shape_ch_const_u16, conv2d_86_t_weight_0_ptr_const_s8, conv2d_86_t_out_0_shape_ch_const_u16, conv2d_86_t_weight_1_ptr_const_s32, conv2d_86_t_in_0_fmt_zero_const_s8, conv2d_86_t_out_0_fmt_zero_const_s8, conv2d_86_t_in_0_fmt_scale_const_f32, conv2d_86_t_out_0_fmt_scale_const_f32, conv2d_86_t_weight_0_fmt_scale_const_f32, conv2d_86_l_out_ch_format_const_layer_format_type, conv2d_86_t_out_0_ptr_s8, 1, 512, conv2d_86_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(86, 1, {(stai_ptr) conv2d_86_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_86 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_87_pad_before */
  {
      const ai_ptr conv2d_87_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 58112);
    ai_ptr conv2d_87_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 231424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(87, 1, {(stai_ptr) conv2d_87_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_87_pad_before_t_in_0_ptr_const_ptr, conv2d_87_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_87_pad_before_v_pad_constant_value_const_s8), conv2d_87_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_87_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(87, 1, {(stai_ptr) conv2d_87_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_87_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_87 */
  {
      const ai_i8* conv2d_87_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    const ai_i8* conv2d_87_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 122228);
    const ai_i32* conv2d_87_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 122804);
    ai_i8* conv2d_87_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 62576);
    ai_i16* conv2d_87_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(87, 1, {(stai_ptr) conv2d_87_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_87_t_in_0_ptr_const_s8, conv2d_87_t_in_0_shape_w_const_u16, conv2d_87_t_in_0_shape_h_const_u16, conv2d_87_t_in_0_shape_ch_const_u16, conv2d_87_t_weight_0_ptr_const_s8, conv2d_87_l_stride_1_const_u16, conv2d_87_l_stride_0_const_u16, conv2d_87_t_weight_1_ptr_const_s32, conv2d_87_t_in_0_fmt_zero_const_s8, conv2d_87_t_out_0_fmt_zero_const_s8, conv2d_87_t_in_0_fmt_scale_const_f32, conv2d_87_t_out_0_fmt_scale_const_f32, conv2d_87_t_weight_0_fmt_scale_const_f32, conv2d_87_t_out_0_ptr_s8, conv2d_87_t_out_0_shape_w_const_u16, conv2d_87_t_out_0_shape_h_const_u16, 0, 4976, conv2d_87_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(87, 1, {(stai_ptr) conv2d_87_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_87 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_88 */
  {
      const ai_i8* conv2d_88_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 62576);
    const ai_i8* conv2d_88_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 123060);
    const ai_i32* conv2d_88_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 127156);
    ai_i8* conv2d_88_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    ai_i16* conv2d_88_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(88, 1, {(stai_ptr) conv2d_88_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_88_t_in_0_ptr_const_s8, conv2d_88_t_in_0_shape_w_const_u16, conv2d_88_t_in_0_shape_h_const_u16, conv2d_88_l_stride_1_const_u16, conv2d_88_l_stride_0_const_u16, conv2d_88_t_in_0_shape_ch_const_u16, conv2d_88_t_weight_0_ptr_const_s8, conv2d_88_t_out_0_shape_ch_const_u16, conv2d_88_t_weight_1_ptr_const_s32, conv2d_88_t_in_0_fmt_zero_const_s8, conv2d_88_t_out_0_fmt_zero_const_s8, conv2d_88_t_in_0_fmt_scale_const_f32, conv2d_88_t_out_0_fmt_scale_const_f32, conv2d_88_t_weight_0_fmt_scale_const_f32, conv2d_88_l_out_ch_format_const_layer_format_type, conv2d_88_t_out_0_ptr_s8, 1, 512, conv2d_88_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(88, 1, {(stai_ptr) conv2d_88_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_88 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_89 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_89(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_89 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_90 */
  {
      const ai_i8* conv2d_90_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 57600);
    const ai_i8* conv2d_90_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 127412);
    const ai_i32* conv2d_90_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 131508);
    ai_i8* conv2d_90_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    ai_i16* conv2d_90_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(90, 1, {(stai_ptr) conv2d_90_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_90_t_in_0_ptr_const_s8, conv2d_90_t_in_0_shape_w_const_u16, conv2d_90_t_in_0_shape_h_const_u16, conv2d_90_l_stride_1_const_u16, conv2d_90_l_stride_0_const_u16, conv2d_90_t_in_0_shape_ch_const_u16, conv2d_90_t_weight_0_ptr_const_s8, conv2d_90_t_out_0_shape_ch_const_u16, conv2d_90_t_weight_1_ptr_const_s32, conv2d_90_t_in_0_fmt_zero_const_s8, conv2d_90_t_out_0_fmt_zero_const_s8, conv2d_90_t_in_0_fmt_scale_const_f32, conv2d_90_t_out_0_fmt_scale_const_f32, conv2d_90_t_weight_0_fmt_scale_const_f32, conv2d_90_l_out_ch_format_const_layer_format_type, conv2d_90_t_out_0_ptr_s8, 1, 512, conv2d_90_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(90, 1, {(stai_ptr) conv2d_90_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_90 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_91_pad_before */
  {
      const ai_ptr conv2d_91_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 115200);
    ai_ptr conv2d_91_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 231424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(91, 1, {(stai_ptr) conv2d_91_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_91_pad_before_t_in_0_ptr_const_ptr, conv2d_91_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_91_pad_before_v_pad_constant_value_const_s8), conv2d_91_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_91_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(91, 1, {(stai_ptr) conv2d_91_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_91_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_91 */
  {
      const ai_i8* conv2d_91_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    const ai_i8* conv2d_91_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 131764);
    const ai_i32* conv2d_91_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 132340);
    ai_i8* conv2d_91_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    ai_i16* conv2d_91_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(91, 1, {(stai_ptr) conv2d_91_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_91_t_in_0_ptr_const_s8, conv2d_91_t_in_0_shape_w_const_u16, conv2d_91_t_in_0_shape_h_const_u16, conv2d_91_t_in_0_shape_ch_const_u16, conv2d_91_t_weight_0_ptr_const_s8, conv2d_91_l_stride_1_const_u16, conv2d_91_l_stride_0_const_u16, conv2d_91_t_weight_1_ptr_const_s32, conv2d_91_t_in_0_fmt_zero_const_s8, conv2d_91_t_out_0_fmt_zero_const_s8, conv2d_91_t_in_0_fmt_scale_const_f32, conv2d_91_t_out_0_fmt_scale_const_f32, conv2d_91_t_weight_0_fmt_scale_const_f32, conv2d_91_t_out_0_ptr_s8, conv2d_91_t_out_0_shape_w_const_u16, conv2d_91_t_out_0_shape_h_const_u16, 0, 4976, conv2d_91_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(91, 1, {(stai_ptr) conv2d_91_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_91 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_92 */
  {
      const ai_i8* conv2d_92_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    const ai_i8* conv2d_92_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 132596);
    const ai_i32* conv2d_92_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 136692);
    ai_i8* conv2d_92_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    ai_i16* conv2d_92_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(92, 1, {(stai_ptr) conv2d_92_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_92_t_in_0_ptr_const_s8, conv2d_92_t_in_0_shape_w_const_u16, conv2d_92_t_in_0_shape_h_const_u16, conv2d_92_l_stride_1_const_u16, conv2d_92_l_stride_0_const_u16, conv2d_92_t_in_0_shape_ch_const_u16, conv2d_92_t_weight_0_ptr_const_s8, conv2d_92_t_out_0_shape_ch_const_u16, conv2d_92_t_weight_1_ptr_const_s32, conv2d_92_t_in_0_fmt_zero_const_s8, conv2d_92_t_out_0_fmt_zero_const_s8, conv2d_92_t_in_0_fmt_scale_const_f32, conv2d_92_t_out_0_fmt_scale_const_f32, conv2d_92_t_weight_0_fmt_scale_const_f32, conv2d_92_l_out_ch_format_const_layer_format_type, conv2d_92_t_out_0_ptr_s8, 1, 512, conv2d_92_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(92, 1, {(stai_ptr) conv2d_92_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_92 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_93 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_93(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_93 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_94 */
  {
      const ai_i8* conv2d_94_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_94_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 136948);
    const ai_i32* conv2d_94_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 141044);
    ai_i8* conv2d_94_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 58112);
    ai_i16* conv2d_94_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(94, 1, {(stai_ptr) conv2d_94_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_94_t_in_0_ptr_const_s8, conv2d_94_t_in_0_shape_w_const_u16, conv2d_94_t_in_0_shape_h_const_u16, conv2d_94_l_stride_1_const_u16, conv2d_94_l_stride_0_const_u16, conv2d_94_t_in_0_shape_ch_const_u16, conv2d_94_t_weight_0_ptr_const_s8, conv2d_94_t_out_0_shape_ch_const_u16, conv2d_94_t_weight_1_ptr_const_s32, conv2d_94_t_in_0_fmt_zero_const_s8, conv2d_94_t_out_0_fmt_zero_const_s8, conv2d_94_t_in_0_fmt_scale_const_f32, conv2d_94_t_out_0_fmt_scale_const_f32, conv2d_94_t_weight_0_fmt_scale_const_f32, conv2d_94_l_out_ch_format_const_layer_format_type, conv2d_94_t_out_0_ptr_s8, 1, 512, conv2d_94_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(94, 1, {(stai_ptr) conv2d_94_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_94 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_95_pad_before */
  {
      const ai_ptr conv2d_95_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 58112);
    ai_ptr conv2d_95_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 231424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(95, 1, {(stai_ptr) conv2d_95_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_95_pad_before_t_in_0_ptr_const_ptr, conv2d_95_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_95_pad_before_v_pad_constant_value_const_s8), conv2d_95_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_95_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(95, 1, {(stai_ptr) conv2d_95_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_95_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_95 */
  {
      const ai_i8* conv2d_95_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    const ai_i8* conv2d_95_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 141300);
    const ai_i32* conv2d_95_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 141876);
    ai_i8* conv2d_95_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 62576);
    ai_i16* conv2d_95_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(95, 1, {(stai_ptr) conv2d_95_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_95_t_in_0_ptr_const_s8, conv2d_95_t_in_0_shape_w_const_u16, conv2d_95_t_in_0_shape_h_const_u16, conv2d_95_t_in_0_shape_ch_const_u16, conv2d_95_t_weight_0_ptr_const_s8, conv2d_95_l_stride_1_const_u16, conv2d_95_l_stride_0_const_u16, conv2d_95_t_weight_1_ptr_const_s32, conv2d_95_t_in_0_fmt_zero_const_s8, conv2d_95_t_out_0_fmt_zero_const_s8, conv2d_95_t_in_0_fmt_scale_const_f32, conv2d_95_t_out_0_fmt_scale_const_f32, conv2d_95_t_weight_0_fmt_scale_const_f32, conv2d_95_t_out_0_ptr_s8, conv2d_95_t_out_0_shape_w_const_u16, conv2d_95_t_out_0_shape_h_const_u16, 0, 4976, conv2d_95_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(95, 1, {(stai_ptr) conv2d_95_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_95 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_96 */
  {
      const ai_i8* conv2d_96_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 62576);
    const ai_i8* conv2d_96_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 142132);
    const ai_i32* conv2d_96_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 146228);
    ai_i8* conv2d_96_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    ai_i16* conv2d_96_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(96, 1, {(stai_ptr) conv2d_96_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_96_t_in_0_ptr_const_s8, conv2d_96_t_in_0_shape_w_const_u16, conv2d_96_t_in_0_shape_h_const_u16, conv2d_96_l_stride_1_const_u16, conv2d_96_l_stride_0_const_u16, conv2d_96_t_in_0_shape_ch_const_u16, conv2d_96_t_weight_0_ptr_const_s8, conv2d_96_t_out_0_shape_ch_const_u16, conv2d_96_t_weight_1_ptr_const_s32, conv2d_96_t_in_0_fmt_zero_const_s8, conv2d_96_t_out_0_fmt_zero_const_s8, conv2d_96_t_in_0_fmt_scale_const_f32, conv2d_96_t_out_0_fmt_scale_const_f32, conv2d_96_t_weight_0_fmt_scale_const_f32, conv2d_96_l_out_ch_format_const_layer_format_type, conv2d_96_t_out_0_ptr_s8, 1, 512, conv2d_96_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(96, 1, {(stai_ptr) conv2d_96_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_96 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_97 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_97(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_97 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_98 */
  {
      const ai_i8* conv2d_98_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 57600);
    const ai_i8* conv2d_98_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 146484);
    const ai_i32* conv2d_98_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 150580);
    ai_i8* conv2d_98_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    ai_i16* conv2d_98_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(98, 1, {(stai_ptr) conv2d_98_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_98_t_in_0_ptr_const_s8, conv2d_98_t_in_0_shape_w_const_u16, conv2d_98_t_in_0_shape_h_const_u16, conv2d_98_l_stride_1_const_u16, conv2d_98_l_stride_0_const_u16, conv2d_98_t_in_0_shape_ch_const_u16, conv2d_98_t_weight_0_ptr_const_s8, conv2d_98_t_out_0_shape_ch_const_u16, conv2d_98_t_weight_1_ptr_const_s32, conv2d_98_t_in_0_fmt_zero_const_s8, conv2d_98_t_out_0_fmt_zero_const_s8, conv2d_98_t_in_0_fmt_scale_const_f32, conv2d_98_t_out_0_fmt_scale_const_f32, conv2d_98_t_weight_0_fmt_scale_const_f32, conv2d_98_l_out_ch_format_const_layer_format_type, conv2d_98_t_out_0_ptr_s8, 1, 512, conv2d_98_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(98, 1, {(stai_ptr) conv2d_98_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_98 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_99_pad_before */
  {
      const ai_ptr conv2d_99_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 115200);
    ai_ptr conv2d_99_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 231424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(99, 1, {(stai_ptr) conv2d_99_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_99_pad_before_t_in_0_ptr_const_ptr, conv2d_99_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_99_pad_before_v_pad_constant_value_const_s8), conv2d_99_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_99_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(99, 1, {(stai_ptr) conv2d_99_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_99_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_99 */
  {
      const ai_i8* conv2d_99_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    const ai_i8* conv2d_99_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 150836);
    const ai_i32* conv2d_99_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 151412);
    ai_i8* conv2d_99_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    ai_i16* conv2d_99_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(99, 1, {(stai_ptr) conv2d_99_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_99_t_in_0_ptr_const_s8, conv2d_99_t_in_0_shape_w_const_u16, conv2d_99_t_in_0_shape_h_const_u16, conv2d_99_t_in_0_shape_ch_const_u16, conv2d_99_t_weight_0_ptr_const_s8, conv2d_99_l_stride_1_const_u16, conv2d_99_l_stride_0_const_u16, conv2d_99_t_weight_1_ptr_const_s32, conv2d_99_t_in_0_fmt_zero_const_s8, conv2d_99_t_out_0_fmt_zero_const_s8, conv2d_99_t_in_0_fmt_scale_const_f32, conv2d_99_t_out_0_fmt_scale_const_f32, conv2d_99_t_weight_0_fmt_scale_const_f32, conv2d_99_t_out_0_ptr_s8, conv2d_99_t_out_0_shape_w_const_u16, conv2d_99_t_out_0_shape_h_const_u16, 0, 4976, conv2d_99_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(99, 1, {(stai_ptr) conv2d_99_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_99 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_100 */
  {
      const ai_i8* conv2d_100_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 115200);
    const ai_i8* conv2d_100_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 151668);
    const ai_i32* conv2d_100_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 155764);
    ai_i8* conv2d_100_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 231424);
    ai_i16* conv2d_100_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(100, 1, {(stai_ptr) conv2d_100_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_100_t_in_0_ptr_const_s8, conv2d_100_t_in_0_shape_w_const_u16, conv2d_100_t_in_0_shape_h_const_u16, conv2d_100_l_stride_1_const_u16, conv2d_100_l_stride_0_const_u16, conv2d_100_t_in_0_shape_ch_const_u16, conv2d_100_t_weight_0_ptr_const_s8, conv2d_100_t_out_0_shape_ch_const_u16, conv2d_100_t_weight_1_ptr_const_s32, conv2d_100_t_in_0_fmt_zero_const_s8, conv2d_100_t_out_0_fmt_zero_const_s8, conv2d_100_t_in_0_fmt_scale_const_f32, conv2d_100_t_out_0_fmt_scale_const_f32, conv2d_100_t_weight_0_fmt_scale_const_f32, conv2d_100_l_out_ch_format_const_layer_format_type, conv2d_100_t_out_0_ptr_s8, 1, 512, conv2d_100_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(100, 1, {(stai_ptr) conv2d_100_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_100 */
  /* LITE_KERNEL_SECTION BEGIN eltwise_101 */
  {
    
  forward_lite_eltwise_integer_INT8_eltwise_101(net_ctx);
  }
  /* LITE_KERNEL_SECTION END eltwise_101 */
  /* LITE_KERNEL_SECTION BEGIN concat_103 */
  {
    
  forward_lite_concat_concat_103(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_103 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_104 */
  {
      const ai_i8* conv2d_104_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 57600);
    const ai_i8* conv2d_104_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 156020);
    const ai_i32* conv2d_104_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 172404);
    ai_i8* conv2d_104_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 172800);
    ai_i16* conv2d_104_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(104, 1, {(stai_ptr) conv2d_104_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_104_t_in_0_ptr_const_s8, conv2d_104_t_in_0_shape_w_const_u16, conv2d_104_t_in_0_shape_h_const_u16, conv2d_104_l_stride_1_const_u16, conv2d_104_l_stride_0_const_u16, conv2d_104_t_in_0_shape_ch_const_u16, conv2d_104_t_weight_0_ptr_const_s8, conv2d_104_t_out_0_shape_ch_const_u16, conv2d_104_t_weight_1_ptr_const_s32, conv2d_104_t_in_0_fmt_zero_const_s8, conv2d_104_t_out_0_fmt_zero_const_s8, conv2d_104_t_in_0_fmt_scale_const_f32, conv2d_104_t_out_0_fmt_scale_const_f32, conv2d_104_t_weight_0_fmt_scale_const_f32, conv2d_104_l_out_ch_format_const_layer_format_type, conv2d_104_t_out_0_ptr_s8, 1, 1024, conv2d_104_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(104, 1, {(stai_ptr) conv2d_104_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_104 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_105_pad_before */
  {
      const ai_ptr conv2d_105_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 172800);
    ai_ptr conv2d_105_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(105, 1, {(stai_ptr) conv2d_105_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_105_pad_before_t_in_0_ptr_const_ptr, conv2d_105_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_105_pad_before_v_pad_constant_value_const_s8), conv2d_105_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_105_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(0), (ai_i32)(8192), (ai_i32)(0), (ai_i32)(256));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(105, 1, {(stai_ptr) conv2d_105_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_105_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_105 */
  {
      const ai_i8* conv2d_105_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_105_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 172916);
    const ai_i32* conv2d_105_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 174068);
    ai_i8* conv2d_105_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 136560);
    ai_i16* conv2d_105_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 131072);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(105, 1, {(stai_ptr) conv2d_105_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_105_t_in_0_ptr_const_s8, conv2d_105_t_in_0_shape_w_const_u16, conv2d_105_t_in_0_shape_h_const_u16, conv2d_105_t_in_0_shape_ch_const_u16, conv2d_105_t_weight_0_ptr_const_s8, conv2d_105_l_stride_1_const_u16, conv2d_105_l_stride_0_const_u16, conv2d_105_t_weight_1_ptr_const_s32, conv2d_105_t_in_0_fmt_zero_const_s8, conv2d_105_t_out_0_fmt_zero_const_s8, conv2d_105_t_in_0_fmt_scale_const_f32, conv2d_105_t_out_0_fmt_scale_const_f32, conv2d_105_t_weight_0_fmt_scale_const_f32, conv2d_105_t_out_0_ptr_s8, conv2d_105_t_out_0_shape_w_const_u16, conv2d_105_t_out_0_shape_h_const_u16, 0, 5488, conv2d_105_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(105, 1, {(stai_ptr) conv2d_105_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_105 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_106 */
  {
      const ai_i8* conv2d_106_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 136560);
    const ai_i8* conv2d_106_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 174580);
    const ai_i32* conv2d_106_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 207348);
    ai_i8* conv2d_106_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 2048);
    ai_i16* conv2d_106_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(106, 1, {(stai_ptr) conv2d_106_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_106_t_in_0_ptr_const_s8, conv2d_106_t_in_0_shape_w_const_u16, conv2d_106_t_in_0_shape_h_const_u16, conv2d_106_l_stride_1_const_u16, conv2d_106_l_stride_0_const_u16, conv2d_106_t_in_0_shape_ch_const_u16, conv2d_106_t_weight_0_ptr_const_s8, conv2d_106_t_out_0_shape_ch_const_u16, conv2d_106_t_weight_1_ptr_const_s32, conv2d_106_t_in_0_fmt_zero_const_s8, conv2d_106_t_out_0_fmt_zero_const_s8, conv2d_106_t_in_0_fmt_scale_const_f32, conv2d_106_t_out_0_fmt_scale_const_f32, conv2d_106_t_weight_0_fmt_scale_const_f32, conv2d_106_l_out_ch_format_const_layer_format_type, conv2d_106_t_out_0_ptr_s8, 1, 2048, conv2d_106_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(106, 1, {(stai_ptr) conv2d_106_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_106 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_107 */
  {
      const ai_i8* conv2d_107_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 2048);
    const ai_i8* conv2d_107_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 208372);
    const ai_i32* conv2d_107_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 241140);
    ai_i8* conv2d_107_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 59648);
    ai_i16* conv2d_107_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(107, 1, {(stai_ptr) conv2d_107_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_107_t_in_0_ptr_const_s8, conv2d_107_t_in_0_shape_w_const_u16, conv2d_107_t_in_0_shape_h_const_u16, conv2d_107_l_stride_1_const_u16, conv2d_107_l_stride_0_const_u16, conv2d_107_t_in_0_shape_ch_const_u16, conv2d_107_t_weight_0_ptr_const_s8, conv2d_107_t_out_0_shape_ch_const_u16, conv2d_107_t_weight_1_ptr_const_s32, conv2d_107_t_in_0_fmt_zero_const_s8, conv2d_107_t_out_0_fmt_zero_const_s8, conv2d_107_t_in_0_fmt_scale_const_f32, conv2d_107_t_out_0_fmt_scale_const_f32, conv2d_107_t_weight_0_fmt_scale_const_f32, conv2d_107_l_out_ch_format_const_layer_format_type, conv2d_107_t_out_0_ptr_s8, 1, 1024, conv2d_107_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(107, 1, {(stai_ptr) conv2d_107_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_107 */
  /* LITE_KERNEL_SECTION BEGIN pool_110 */
  {
      const ai_i8* pool_110_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 59648);
    ai_i8* pool_110_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(110, 1, {(stai_ptr) pool_110_t_in_0_ptr_const_s8});
    
  forward_lite_maxpool_is8os8_scalepos(pool_110_t_in_0_ptr_const_s8, pool_110_t_out_0_ptr_s8, pool_110_t_in_0_shape_w_const_u16, pool_110_t_in_0_shape_h_const_u16, pool_110_t_in_0_shape_ch_const_u16, pool_110_l_pool_size_1_const_u16, pool_110_l_pool_size_0_const_u16, pool_110_l_legacy_pool_pad_1_const_u16, pool_110_l_legacy_pool_pad_0_const_u16, pool_110_l_pool_stride_1_const_u16, pool_110_l_pool_stride_0_const_u16, pool_110_t_out_0_shape_w_const_u16, pool_110_t_out_0_shape_h_const_u16, 1.0f, pool_110_t_in_0_fmt_zero_const_s8, pool_110_t_out_0_fmt_zero_const_s8);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(110, 1, {(stai_ptr) pool_110_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END pool_110 */
  /* LITE_KERNEL_SECTION BEGIN pool_109 */
  {
      const ai_i8* pool_109_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 59648);
    ai_i8* pool_109_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 28800);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(109, 1, {(stai_ptr) pool_109_t_in_0_ptr_const_s8});
    
  forward_lite_maxpool_is8os8_scalepos(pool_109_t_in_0_ptr_const_s8, pool_109_t_out_0_ptr_s8, pool_109_t_in_0_shape_w_const_u16, pool_109_t_in_0_shape_h_const_u16, pool_109_t_in_0_shape_ch_const_u16, pool_109_l_pool_size_1_const_u16, pool_109_l_pool_size_0_const_u16, pool_109_l_legacy_pool_pad_1_const_u16, pool_109_l_legacy_pool_pad_0_const_u16, pool_109_l_pool_stride_1_const_u16, pool_109_l_pool_stride_0_const_u16, pool_109_t_out_0_shape_w_const_u16, pool_109_t_out_0_shape_h_const_u16, 1.0f, pool_109_t_in_0_fmt_zero_const_s8, pool_109_t_out_0_fmt_zero_const_s8);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(109, 1, {(stai_ptr) pool_109_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END pool_109 */
  /* LITE_KERNEL_SECTION BEGIN pool_108 */
  {
      const ai_i8* pool_108_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 59648);
    ai_i8* pool_108_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(108, 1, {(stai_ptr) pool_108_t_in_0_ptr_const_s8});
    
  forward_lite_maxpool_is8os8_scalepos(pool_108_t_in_0_ptr_const_s8, pool_108_t_out_0_ptr_s8, pool_108_t_in_0_shape_w_const_u16, pool_108_t_in_0_shape_h_const_u16, pool_108_t_in_0_shape_ch_const_u16, pool_108_l_pool_size_1_const_u16, pool_108_l_pool_size_0_const_u16, pool_108_l_legacy_pool_pad_1_const_u16, pool_108_l_legacy_pool_pad_0_const_u16, pool_108_l_pool_stride_1_const_u16, pool_108_l_pool_stride_0_const_u16, pool_108_t_out_0_shape_w_const_u16, pool_108_t_out_0_shape_h_const_u16, 1.0f, pool_108_t_in_0_fmt_zero_const_s8, pool_108_t_out_0_fmt_zero_const_s8);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(108, 1, {(stai_ptr) pool_108_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END pool_108 */
  /* LITE_KERNEL_SECTION BEGIN concat_111 */
  {
    
  forward_lite_concat_concat_111(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_111 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_112 */
  {
      const ai_i8* conv2d_112_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 576000);
    const ai_i8* conv2d_112_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 241652);
    const ai_i32* conv2d_112_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 372724);
    ai_i8* conv2d_112_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 2048);
    ai_i16* conv2d_112_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(112, 1, {(stai_ptr) conv2d_112_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_112_t_in_0_ptr_const_s8, conv2d_112_t_in_0_shape_w_const_u16, conv2d_112_t_in_0_shape_h_const_u16, conv2d_112_l_stride_1_const_u16, conv2d_112_l_stride_0_const_u16, conv2d_112_t_in_0_shape_ch_const_u16, conv2d_112_t_weight_0_ptr_const_s8, conv2d_112_t_out_0_shape_ch_const_u16, conv2d_112_t_weight_1_ptr_const_s32, conv2d_112_t_in_0_fmt_zero_const_s8, conv2d_112_t_out_0_fmt_zero_const_s8, conv2d_112_t_in_0_fmt_scale_const_f32, conv2d_112_t_out_0_fmt_scale_const_f32, conv2d_112_t_weight_0_fmt_scale_const_f32, conv2d_112_l_out_ch_format_const_layer_format_type, conv2d_112_t_out_0_ptr_s8, 1, 2048, conv2d_112_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(112, 1, {(stai_ptr) conv2d_112_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_112 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_123 */
  {
      const ai_i8* conv2d_123_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 2048);
    const ai_i8* conv2d_123_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 373748);
    const ai_i32* conv2d_123_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 406516);
    ai_i8* conv2d_123_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 59648);
    ai_i16* conv2d_123_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(123, 1, {(stai_ptr) conv2d_123_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_123_t_in_0_ptr_const_s8, conv2d_123_t_in_0_shape_w_const_u16, conv2d_123_t_in_0_shape_h_const_u16, conv2d_123_l_stride_1_const_u16, conv2d_123_l_stride_0_const_u16, conv2d_123_t_in_0_shape_ch_const_u16, conv2d_123_t_weight_0_ptr_const_s8, conv2d_123_t_out_0_shape_ch_const_u16, conv2d_123_t_weight_1_ptr_const_s32, conv2d_123_t_in_0_fmt_zero_const_s8, conv2d_123_t_out_0_fmt_zero_const_s8, conv2d_123_t_in_0_fmt_scale_const_f32, conv2d_123_t_out_0_fmt_scale_const_f32, conv2d_123_t_weight_0_fmt_scale_const_f32, conv2d_123_l_out_ch_format_const_layer_format_type, conv2d_123_t_out_0_ptr_s8, 1, 1024, conv2d_123_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(123, 1, {(stai_ptr) conv2d_123_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_123 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_113 */
  {
      const ai_i8* conv2d_113_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 2048);
    const ai_i8* conv2d_113_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 407028);
    const ai_i32* conv2d_113_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 439796);
    ai_i8* conv2d_113_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    ai_i16* conv2d_113_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(113, 1, {(stai_ptr) conv2d_113_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_113_t_in_0_ptr_const_s8, conv2d_113_t_in_0_shape_w_const_u16, conv2d_113_t_in_0_shape_h_const_u16, conv2d_113_l_stride_1_const_u16, conv2d_113_l_stride_0_const_u16, conv2d_113_t_in_0_shape_ch_const_u16, conv2d_113_t_weight_0_ptr_const_s8, conv2d_113_t_out_0_shape_ch_const_u16, conv2d_113_t_weight_1_ptr_const_s32, conv2d_113_t_in_0_fmt_zero_const_s8, conv2d_113_t_out_0_fmt_zero_const_s8, conv2d_113_t_in_0_fmt_scale_const_f32, conv2d_113_t_out_0_fmt_scale_const_f32, conv2d_113_t_weight_0_fmt_scale_const_f32, conv2d_113_l_out_ch_format_const_layer_format_type, conv2d_113_t_out_0_ptr_s8, 1, 1024, conv2d_113_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(113, 1, {(stai_ptr) conv2d_113_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_113 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_114 */
  {
      const ai_i8* conv2d_114_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    const ai_i8* conv2d_114_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 440308);
    const ai_i32* conv2d_114_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 456692);
    ai_i8* conv2d_114_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 1024);
    ai_i16* conv2d_114_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(114, 1, {(stai_ptr) conv2d_114_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_114_t_in_0_ptr_const_s8, conv2d_114_t_in_0_shape_w_const_u16, conv2d_114_t_in_0_shape_h_const_u16, conv2d_114_l_stride_1_const_u16, conv2d_114_l_stride_0_const_u16, conv2d_114_t_in_0_shape_ch_const_u16, conv2d_114_t_weight_0_ptr_const_s8, conv2d_114_t_out_0_shape_ch_const_u16, conv2d_114_t_weight_1_ptr_const_s32, conv2d_114_t_in_0_fmt_zero_const_s8, conv2d_114_t_out_0_fmt_zero_const_s8, conv2d_114_t_in_0_fmt_scale_const_f32, conv2d_114_t_out_0_fmt_scale_const_f32, conv2d_114_t_weight_0_fmt_scale_const_f32, conv2d_114_l_out_ch_format_const_layer_format_type, conv2d_114_t_out_0_ptr_s8, 1, 1024, conv2d_114_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(114, 1, {(stai_ptr) conv2d_114_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_114 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_115_pad_before */
  {
      const ai_ptr conv2d_115_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 1024);
    ai_ptr conv2d_115_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 88448);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(115, 1, {(stai_ptr) conv2d_115_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_115_pad_before_t_in_0_ptr_const_ptr, conv2d_115_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_115_pad_before_v_pad_constant_value_const_s8), conv2d_115_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_115_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2176), (ai_i32)(2176), (ai_i32)(128), (ai_i32)(128));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(115, 1, {(stai_ptr) conv2d_115_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_115_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_115 */
  {
      const ai_i8* conv2d_115_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    const ai_i8* conv2d_115_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 457204);
    const ai_i32* conv2d_115_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 458356);
    ai_i8* conv2d_115_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 5488);
    ai_i16* conv2d_115_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(115, 1, {(stai_ptr) conv2d_115_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_115_t_in_0_ptr_const_s8, conv2d_115_t_in_0_shape_w_const_u16, conv2d_115_t_in_0_shape_h_const_u16, conv2d_115_t_in_0_shape_ch_const_u16, conv2d_115_t_weight_0_ptr_const_s8, conv2d_115_l_stride_1_const_u16, conv2d_115_l_stride_0_const_u16, conv2d_115_t_weight_1_ptr_const_s32, conv2d_115_t_in_0_fmt_zero_const_s8, conv2d_115_t_out_0_fmt_zero_const_s8, conv2d_115_t_in_0_fmt_scale_const_f32, conv2d_115_t_out_0_fmt_scale_const_f32, conv2d_115_t_weight_0_fmt_scale_const_f32, conv2d_115_t_out_0_ptr_s8, conv2d_115_t_out_0_shape_w_const_u16, conv2d_115_t_out_0_shape_h_const_u16, 0, 5488, conv2d_115_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(115, 1, {(stai_ptr) conv2d_115_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_115 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_116 */
  {
      const ai_i8* conv2d_116_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 5488);
    const ai_i8* conv2d_116_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 458868);
    const ai_i32* conv2d_116_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 475252);
    ai_i8* conv2d_116_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    ai_i16* conv2d_116_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(116, 1, {(stai_ptr) conv2d_116_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_116_t_in_0_ptr_const_s8, conv2d_116_t_in_0_shape_w_const_u16, conv2d_116_t_in_0_shape_h_const_u16, conv2d_116_l_stride_1_const_u16, conv2d_116_l_stride_0_const_u16, conv2d_116_t_in_0_shape_ch_const_u16, conv2d_116_t_weight_0_ptr_const_s8, conv2d_116_t_out_0_shape_ch_const_u16, conv2d_116_t_weight_1_ptr_const_s32, conv2d_116_t_in_0_fmt_zero_const_s8, conv2d_116_t_out_0_fmt_zero_const_s8, conv2d_116_t_in_0_fmt_scale_const_f32, conv2d_116_t_out_0_fmt_scale_const_f32, conv2d_116_t_weight_0_fmt_scale_const_f32, conv2d_116_l_out_ch_format_const_layer_format_type, conv2d_116_t_out_0_ptr_s8, 1, 1024, conv2d_116_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(116, 1, {(stai_ptr) conv2d_116_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_116 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_117 */
  {
      const ai_i8* conv2d_117_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    const ai_i8* conv2d_117_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 475764);
    const ai_i32* conv2d_117_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 492148);
    ai_i8* conv2d_117_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 1024);
    ai_i16* conv2d_117_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(117, 1, {(stai_ptr) conv2d_117_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_117_t_in_0_ptr_const_s8, conv2d_117_t_in_0_shape_w_const_u16, conv2d_117_t_in_0_shape_h_const_u16, conv2d_117_l_stride_1_const_u16, conv2d_117_l_stride_0_const_u16, conv2d_117_t_in_0_shape_ch_const_u16, conv2d_117_t_weight_0_ptr_const_s8, conv2d_117_t_out_0_shape_ch_const_u16, conv2d_117_t_weight_1_ptr_const_s32, conv2d_117_t_in_0_fmt_zero_const_s8, conv2d_117_t_out_0_fmt_zero_const_s8, conv2d_117_t_in_0_fmt_scale_const_f32, conv2d_117_t_out_0_fmt_scale_const_f32, conv2d_117_t_weight_0_fmt_scale_const_f32, conv2d_117_l_out_ch_format_const_layer_format_type, conv2d_117_t_out_0_ptr_s8, 1, 1024, conv2d_117_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(117, 1, {(stai_ptr) conv2d_117_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_117 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_118_pad_before */
  {
      const ai_ptr conv2d_118_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 1024);
    ai_ptr conv2d_118_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 88448);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(118, 1, {(stai_ptr) conv2d_118_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_118_pad_before_t_in_0_ptr_const_ptr, conv2d_118_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_118_pad_before_v_pad_constant_value_const_s8), conv2d_118_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_118_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2176), (ai_i32)(2176), (ai_i32)(128), (ai_i32)(128));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(118, 1, {(stai_ptr) conv2d_118_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_118_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_118 */
  {
      const ai_i8* conv2d_118_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    const ai_i8* conv2d_118_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 492660);
    const ai_i32* conv2d_118_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 493812);
    ai_i8* conv2d_118_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 5488);
    ai_i16* conv2d_118_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(118, 1, {(stai_ptr) conv2d_118_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_118_t_in_0_ptr_const_s8, conv2d_118_t_in_0_shape_w_const_u16, conv2d_118_t_in_0_shape_h_const_u16, conv2d_118_t_in_0_shape_ch_const_u16, conv2d_118_t_weight_0_ptr_const_s8, conv2d_118_l_stride_1_const_u16, conv2d_118_l_stride_0_const_u16, conv2d_118_t_weight_1_ptr_const_s32, conv2d_118_t_in_0_fmt_zero_const_s8, conv2d_118_t_out_0_fmt_zero_const_s8, conv2d_118_t_in_0_fmt_scale_const_f32, conv2d_118_t_out_0_fmt_scale_const_f32, conv2d_118_t_weight_0_fmt_scale_const_f32, conv2d_118_t_out_0_ptr_s8, conv2d_118_t_out_0_shape_w_const_u16, conv2d_118_t_out_0_shape_h_const_u16, 0, 5488, conv2d_118_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(118, 1, {(stai_ptr) conv2d_118_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_118 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_119 */
  {
      const ai_i8* conv2d_119_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 5488);
    const ai_i8* conv2d_119_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 494324);
    const ai_i32* conv2d_119_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 510708);
    ai_i8* conv2d_119_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    ai_i16* conv2d_119_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(119, 1, {(stai_ptr) conv2d_119_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_119_t_in_0_ptr_const_s8, conv2d_119_t_in_0_shape_w_const_u16, conv2d_119_t_in_0_shape_h_const_u16, conv2d_119_l_stride_1_const_u16, conv2d_119_l_stride_0_const_u16, conv2d_119_t_in_0_shape_ch_const_u16, conv2d_119_t_weight_0_ptr_const_s8, conv2d_119_t_out_0_shape_ch_const_u16, conv2d_119_t_weight_1_ptr_const_s32, conv2d_119_t_in_0_fmt_zero_const_s8, conv2d_119_t_out_0_fmt_zero_const_s8, conv2d_119_t_in_0_fmt_scale_const_f32, conv2d_119_t_out_0_fmt_scale_const_f32, conv2d_119_t_weight_0_fmt_scale_const_f32, conv2d_119_l_out_ch_format_const_layer_format_type, conv2d_119_t_out_0_ptr_s8, 1, 1024, conv2d_119_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(119, 1, {(stai_ptr) conv2d_119_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_119 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_120 */
  {
      const ai_i8* conv2d_120_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    const ai_i8* conv2d_120_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 511220);
    const ai_i32* conv2d_120_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 527604);
    ai_i8* conv2d_120_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 1024);
    ai_i16* conv2d_120_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(120, 1, {(stai_ptr) conv2d_120_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_120_t_in_0_ptr_const_s8, conv2d_120_t_in_0_shape_w_const_u16, conv2d_120_t_in_0_shape_h_const_u16, conv2d_120_l_stride_1_const_u16, conv2d_120_l_stride_0_const_u16, conv2d_120_t_in_0_shape_ch_const_u16, conv2d_120_t_weight_0_ptr_const_s8, conv2d_120_t_out_0_shape_ch_const_u16, conv2d_120_t_weight_1_ptr_const_s32, conv2d_120_t_in_0_fmt_zero_const_s8, conv2d_120_t_out_0_fmt_zero_const_s8, conv2d_120_t_in_0_fmt_scale_const_f32, conv2d_120_t_out_0_fmt_scale_const_f32, conv2d_120_t_weight_0_fmt_scale_const_f32, conv2d_120_l_out_ch_format_const_layer_format_type, conv2d_120_t_out_0_ptr_s8, 1, 1024, conv2d_120_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(120, 1, {(stai_ptr) conv2d_120_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_120 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_121_pad_before */
  {
      const ai_ptr conv2d_121_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 1024);
    ai_ptr conv2d_121_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 88448);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(121, 1, {(stai_ptr) conv2d_121_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_121_pad_before_t_in_0_ptr_const_ptr, conv2d_121_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_121_pad_before_v_pad_constant_value_const_s8), conv2d_121_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_121_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2176), (ai_i32)(2176), (ai_i32)(128), (ai_i32)(128));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(121, 1, {(stai_ptr) conv2d_121_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_121_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_121 */
  {
      const ai_i8* conv2d_121_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    const ai_i8* conv2d_121_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 528116);
    const ai_i32* conv2d_121_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 529268);
    ai_i8* conv2d_121_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 5488);
    ai_i16* conv2d_121_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(121, 1, {(stai_ptr) conv2d_121_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_121_t_in_0_ptr_const_s8, conv2d_121_t_in_0_shape_w_const_u16, conv2d_121_t_in_0_shape_h_const_u16, conv2d_121_t_in_0_shape_ch_const_u16, conv2d_121_t_weight_0_ptr_const_s8, conv2d_121_l_stride_1_const_u16, conv2d_121_l_stride_0_const_u16, conv2d_121_t_weight_1_ptr_const_s32, conv2d_121_t_in_0_fmt_zero_const_s8, conv2d_121_t_out_0_fmt_zero_const_s8, conv2d_121_t_in_0_fmt_scale_const_f32, conv2d_121_t_out_0_fmt_scale_const_f32, conv2d_121_t_weight_0_fmt_scale_const_f32, conv2d_121_t_out_0_ptr_s8, conv2d_121_t_out_0_shape_w_const_u16, conv2d_121_t_out_0_shape_h_const_u16, 0, 5488, conv2d_121_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(121, 1, {(stai_ptr) conv2d_121_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_121 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_122 */
  {
      const ai_i8* conv2d_122_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 5488);
    const ai_i8* conv2d_122_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 529780);
    const ai_i32* conv2d_122_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 546164);
    ai_i8* conv2d_122_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 88448);
    ai_i16* conv2d_122_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(122, 1, {(stai_ptr) conv2d_122_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_122_t_in_0_ptr_const_s8, conv2d_122_t_in_0_shape_w_const_u16, conv2d_122_t_in_0_shape_h_const_u16, conv2d_122_l_stride_1_const_u16, conv2d_122_l_stride_0_const_u16, conv2d_122_t_in_0_shape_ch_const_u16, conv2d_122_t_weight_0_ptr_const_s8, conv2d_122_t_out_0_shape_ch_const_u16, conv2d_122_t_weight_1_ptr_const_s32, conv2d_122_t_in_0_fmt_zero_const_s8, conv2d_122_t_out_0_fmt_zero_const_s8, conv2d_122_t_in_0_fmt_scale_const_f32, conv2d_122_t_out_0_fmt_scale_const_f32, conv2d_122_t_weight_0_fmt_scale_const_f32, conv2d_122_l_out_ch_format_const_layer_format_type, conv2d_122_t_out_0_ptr_s8, 1, 1024, conv2d_122_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(122, 1, {(stai_ptr) conv2d_122_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_122 */
  /* LITE_KERNEL_SECTION BEGIN concat_124 */
  {
    
  forward_lite_concat_concat_124(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_124 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_125 */
  {
      const ai_i8* conv2d_125_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_125_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 546676);
    const ai_i32* conv2d_125_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 612212);
    ai_i8* conv2d_125_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 59648);
    ai_i16* conv2d_125_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 57600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(125, 1, {(stai_ptr) conv2d_125_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_125_t_in_0_ptr_const_s8, conv2d_125_t_in_0_shape_w_const_u16, conv2d_125_t_in_0_shape_h_const_u16, conv2d_125_l_stride_1_const_u16, conv2d_125_l_stride_0_const_u16, conv2d_125_t_in_0_shape_ch_const_u16, conv2d_125_t_weight_0_ptr_const_s8, conv2d_125_t_out_0_shape_ch_const_u16, conv2d_125_t_weight_1_ptr_const_s32, conv2d_125_t_in_0_fmt_zero_const_s8, conv2d_125_t_out_0_fmt_zero_const_s8, conv2d_125_t_in_0_fmt_scale_const_f32, conv2d_125_t_out_0_fmt_scale_const_f32, conv2d_125_t_weight_0_fmt_scale_const_f32, conv2d_125_l_out_ch_format_const_layer_format_type, conv2d_125_t_out_0_ptr_s8, 1, 2048, conv2d_125_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(125, 1, {(stai_ptr) conv2d_125_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_125 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_126 */
  {
      const ai_i8* conv2d_126_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 59648);
    const ai_i8* conv2d_126_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 613236);
    const ai_i32* conv2d_126_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 646004);
    ai_i8* conv2d_126_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 1024);
    ai_i16* conv2d_126_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(126, 1, {(stai_ptr) conv2d_126_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_126_t_in_0_ptr_const_s8, conv2d_126_t_in_0_shape_w_const_u16, conv2d_126_t_in_0_shape_h_const_u16, conv2d_126_l_stride_1_const_u16, conv2d_126_l_stride_0_const_u16, conv2d_126_t_in_0_shape_ch_const_u16, conv2d_126_t_weight_0_ptr_const_s8, conv2d_126_t_out_0_shape_ch_const_u16, conv2d_126_t_weight_1_ptr_const_s32, conv2d_126_t_in_0_fmt_zero_const_s8, conv2d_126_t_out_0_fmt_zero_const_s8, conv2d_126_t_in_0_fmt_scale_const_f32, conv2d_126_t_out_0_fmt_scale_const_f32, conv2d_126_t_weight_0_fmt_scale_const_f32, conv2d_126_l_out_ch_format_const_layer_format_type, conv2d_126_t_out_0_ptr_s8, 1, 1024, conv2d_126_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(126, 1, {(stai_ptr) conv2d_126_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_126 */
  /* LITE_KERNEL_SECTION BEGIN resize_127 */
  {
    
  forward_lite_upsample_nearest_resize_127(net_ctx);
  }
  /* LITE_KERNEL_SECTION END resize_127 */
  /* LITE_KERNEL_SECTION BEGIN concat_128 */
  {
    
  forward_lite_concat_concat_128(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_128 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_139 */
  {
      const ai_i8* conv2d_139_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 576000);
    const ai_i8* conv2d_139_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 646516);
    const ai_i32* conv2d_139_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 662900);
    ai_i8* conv2d_139_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 29824);
    ai_i16* conv2d_139_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(139, 1, {(stai_ptr) conv2d_139_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_139_t_in_0_ptr_const_s8, conv2d_139_t_in_0_shape_w_const_u16, conv2d_139_t_in_0_shape_h_const_u16, conv2d_139_l_stride_1_const_u16, conv2d_139_l_stride_0_const_u16, conv2d_139_t_in_0_shape_ch_const_u16, conv2d_139_t_weight_0_ptr_const_s8, conv2d_139_t_out_0_shape_ch_const_u16, conv2d_139_t_weight_1_ptr_const_s32, conv2d_139_t_in_0_fmt_zero_const_s8, conv2d_139_t_out_0_fmt_zero_const_s8, conv2d_139_t_in_0_fmt_scale_const_f32, conv2d_139_t_out_0_fmt_scale_const_f32, conv2d_139_t_weight_0_fmt_scale_const_f32, conv2d_139_l_out_ch_format_const_layer_format_type, conv2d_139_t_out_0_ptr_s8, 1, 512, conv2d_139_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(139, 1, {(stai_ptr) conv2d_139_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_139 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_129 */
  {
      const ai_i8* conv2d_129_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 576000);
    const ai_i8* conv2d_129_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 663156);
    const ai_i32* conv2d_129_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 679540);
    ai_i8* conv2d_129_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 87424);
    ai_i16* conv2d_129_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(129, 1, {(stai_ptr) conv2d_129_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_129_t_in_0_ptr_const_s8, conv2d_129_t_in_0_shape_w_const_u16, conv2d_129_t_in_0_shape_h_const_u16, conv2d_129_l_stride_1_const_u16, conv2d_129_l_stride_0_const_u16, conv2d_129_t_in_0_shape_ch_const_u16, conv2d_129_t_weight_0_ptr_const_s8, conv2d_129_t_out_0_shape_ch_const_u16, conv2d_129_t_weight_1_ptr_const_s32, conv2d_129_t_in_0_fmt_zero_const_s8, conv2d_129_t_out_0_fmt_zero_const_s8, conv2d_129_t_in_0_fmt_scale_const_f32, conv2d_129_t_out_0_fmt_scale_const_f32, conv2d_129_t_weight_0_fmt_scale_const_f32, conv2d_129_l_out_ch_format_const_layer_format_type, conv2d_129_t_out_0_ptr_s8, 1, 512, conv2d_129_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(129, 1, {(stai_ptr) conv2d_129_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_129 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_130 */
  {
      const ai_i8* conv2d_130_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 87424);
    const ai_i8* conv2d_130_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 679796);
    const ai_i32* conv2d_130_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 683892);
    ai_i8* conv2d_130_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    ai_i16* conv2d_130_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(130, 1, {(stai_ptr) conv2d_130_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_130_t_in_0_ptr_const_s8, conv2d_130_t_in_0_shape_w_const_u16, conv2d_130_t_in_0_shape_h_const_u16, conv2d_130_l_stride_1_const_u16, conv2d_130_l_stride_0_const_u16, conv2d_130_t_in_0_shape_ch_const_u16, conv2d_130_t_weight_0_ptr_const_s8, conv2d_130_t_out_0_shape_ch_const_u16, conv2d_130_t_weight_1_ptr_const_s32, conv2d_130_t_in_0_fmt_zero_const_s8, conv2d_130_t_out_0_fmt_zero_const_s8, conv2d_130_t_in_0_fmt_scale_const_f32, conv2d_130_t_out_0_fmt_scale_const_f32, conv2d_130_t_weight_0_fmt_scale_const_f32, conv2d_130_l_out_ch_format_const_layer_format_type, conv2d_130_t_out_0_ptr_s8, 1, 512, conv2d_130_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(130, 1, {(stai_ptr) conv2d_130_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_130 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_131_pad_before */
  {
      const ai_ptr conv2d_131_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 145024);
    ai_ptr conv2d_131_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 202624);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(131, 1, {(stai_ptr) conv2d_131_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_131_pad_before_t_in_0_ptr_const_ptr, conv2d_131_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_131_pad_before_v_pad_constant_value_const_s8), conv2d_131_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_131_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(131, 1, {(stai_ptr) conv2d_131_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_131_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_131 */
  {
      const ai_i8* conv2d_131_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 202624);
    const ai_i8* conv2d_131_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 684148);
    const ai_i32* conv2d_131_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 684724);
    ai_i8* conv2d_131_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 92400);
    ai_i16* conv2d_131_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 87424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(131, 1, {(stai_ptr) conv2d_131_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_131_t_in_0_ptr_const_s8, conv2d_131_t_in_0_shape_w_const_u16, conv2d_131_t_in_0_shape_h_const_u16, conv2d_131_t_in_0_shape_ch_const_u16, conv2d_131_t_weight_0_ptr_const_s8, conv2d_131_l_stride_1_const_u16, conv2d_131_l_stride_0_const_u16, conv2d_131_t_weight_1_ptr_const_s32, conv2d_131_t_in_0_fmt_zero_const_s8, conv2d_131_t_out_0_fmt_zero_const_s8, conv2d_131_t_in_0_fmt_scale_const_f32, conv2d_131_t_out_0_fmt_scale_const_f32, conv2d_131_t_weight_0_fmt_scale_const_f32, conv2d_131_t_out_0_ptr_s8, conv2d_131_t_out_0_shape_w_const_u16, conv2d_131_t_out_0_shape_h_const_u16, 0, 4976, conv2d_131_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(131, 1, {(stai_ptr) conv2d_131_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_131 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_132 */
  {
      const ai_i8* conv2d_132_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 92400);
    const ai_i8* conv2d_132_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 684980);
    const ai_i32* conv2d_132_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 689076);
    ai_i8* conv2d_132_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 150000);
    ai_i16* conv2d_132_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(132, 1, {(stai_ptr) conv2d_132_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_132_t_in_0_ptr_const_s8, conv2d_132_t_in_0_shape_w_const_u16, conv2d_132_t_in_0_shape_h_const_u16, conv2d_132_l_stride_1_const_u16, conv2d_132_l_stride_0_const_u16, conv2d_132_t_in_0_shape_ch_const_u16, conv2d_132_t_weight_0_ptr_const_s8, conv2d_132_t_out_0_shape_ch_const_u16, conv2d_132_t_weight_1_ptr_const_s32, conv2d_132_t_in_0_fmt_zero_const_s8, conv2d_132_t_out_0_fmt_zero_const_s8, conv2d_132_t_in_0_fmt_scale_const_f32, conv2d_132_t_out_0_fmt_scale_const_f32, conv2d_132_t_weight_0_fmt_scale_const_f32, conv2d_132_l_out_ch_format_const_layer_format_type, conv2d_132_t_out_0_ptr_s8, 1, 512, conv2d_132_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(132, 1, {(stai_ptr) conv2d_132_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_132 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_133 */
  {
      const ai_i8* conv2d_133_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 150000);
    const ai_i8* conv2d_133_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 689332);
    const ai_i32* conv2d_133_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 693428);
    ai_i8* conv2d_133_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 87424);
    ai_i16* conv2d_133_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(133, 1, {(stai_ptr) conv2d_133_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_133_t_in_0_ptr_const_s8, conv2d_133_t_in_0_shape_w_const_u16, conv2d_133_t_in_0_shape_h_const_u16, conv2d_133_l_stride_1_const_u16, conv2d_133_l_stride_0_const_u16, conv2d_133_t_in_0_shape_ch_const_u16, conv2d_133_t_weight_0_ptr_const_s8, conv2d_133_t_out_0_shape_ch_const_u16, conv2d_133_t_weight_1_ptr_const_s32, conv2d_133_t_in_0_fmt_zero_const_s8, conv2d_133_t_out_0_fmt_zero_const_s8, conv2d_133_t_in_0_fmt_scale_const_f32, conv2d_133_t_out_0_fmt_scale_const_f32, conv2d_133_t_weight_0_fmt_scale_const_f32, conv2d_133_l_out_ch_format_const_layer_format_type, conv2d_133_t_out_0_ptr_s8, 1, 512, conv2d_133_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(133, 1, {(stai_ptr) conv2d_133_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_133 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_134_pad_before */
  {
      const ai_ptr conv2d_134_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 87424);
    ai_ptr conv2d_134_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 145024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(134, 1, {(stai_ptr) conv2d_134_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_134_pad_before_t_in_0_ptr_const_ptr, conv2d_134_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_134_pad_before_v_pad_constant_value_const_s8), conv2d_134_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_134_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(134, 1, {(stai_ptr) conv2d_134_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_134_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_134 */
  {
      const ai_i8* conv2d_134_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    const ai_i8* conv2d_134_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 693684);
    const ai_i32* conv2d_134_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 694260);
    ai_i8* conv2d_134_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 210560);
    ai_i16* conv2d_134_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 87424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(134, 1, {(stai_ptr) conv2d_134_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_134_t_in_0_ptr_const_s8, conv2d_134_t_in_0_shape_w_const_u16, conv2d_134_t_in_0_shape_h_const_u16, conv2d_134_t_in_0_shape_ch_const_u16, conv2d_134_t_weight_0_ptr_const_s8, conv2d_134_l_stride_1_const_u16, conv2d_134_l_stride_0_const_u16, conv2d_134_t_weight_1_ptr_const_s32, conv2d_134_t_in_0_fmt_zero_const_s8, conv2d_134_t_out_0_fmt_zero_const_s8, conv2d_134_t_in_0_fmt_scale_const_f32, conv2d_134_t_out_0_fmt_scale_const_f32, conv2d_134_t_weight_0_fmt_scale_const_f32, conv2d_134_t_out_0_ptr_s8, conv2d_134_t_out_0_shape_w_const_u16, conv2d_134_t_out_0_shape_h_const_u16, 0, 4976, conv2d_134_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(134, 1, {(stai_ptr) conv2d_134_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_134 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_135 */
  {
      const ai_i8* conv2d_135_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 210560);
    const ai_i8* conv2d_135_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 694516);
    const ai_i32* conv2d_135_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 698612);
    ai_i8* conv2d_135_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 87424);
    ai_i16* conv2d_135_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(135, 1, {(stai_ptr) conv2d_135_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_135_t_in_0_ptr_const_s8, conv2d_135_t_in_0_shape_w_const_u16, conv2d_135_t_in_0_shape_h_const_u16, conv2d_135_l_stride_1_const_u16, conv2d_135_l_stride_0_const_u16, conv2d_135_t_in_0_shape_ch_const_u16, conv2d_135_t_weight_0_ptr_const_s8, conv2d_135_t_out_0_shape_ch_const_u16, conv2d_135_t_weight_1_ptr_const_s32, conv2d_135_t_in_0_fmt_zero_const_s8, conv2d_135_t_out_0_fmt_zero_const_s8, conv2d_135_t_in_0_fmt_scale_const_f32, conv2d_135_t_out_0_fmt_scale_const_f32, conv2d_135_t_weight_0_fmt_scale_const_f32, conv2d_135_l_out_ch_format_const_layer_format_type, conv2d_135_t_out_0_ptr_s8, 1, 512, conv2d_135_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(135, 1, {(stai_ptr) conv2d_135_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_135 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_136 */
  {
      const ai_i8* conv2d_136_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 87424);
    const ai_i8* conv2d_136_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 698868);
    const ai_i32* conv2d_136_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 702964);
    ai_i8* conv2d_136_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    ai_i16* conv2d_136_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(136, 1, {(stai_ptr) conv2d_136_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_136_t_in_0_ptr_const_s8, conv2d_136_t_in_0_shape_w_const_u16, conv2d_136_t_in_0_shape_h_const_u16, conv2d_136_l_stride_1_const_u16, conv2d_136_l_stride_0_const_u16, conv2d_136_t_in_0_shape_ch_const_u16, conv2d_136_t_weight_0_ptr_const_s8, conv2d_136_t_out_0_shape_ch_const_u16, conv2d_136_t_weight_1_ptr_const_s32, conv2d_136_t_in_0_fmt_zero_const_s8, conv2d_136_t_out_0_fmt_zero_const_s8, conv2d_136_t_in_0_fmt_scale_const_f32, conv2d_136_t_out_0_fmt_scale_const_f32, conv2d_136_t_weight_0_fmt_scale_const_f32, conv2d_136_l_out_ch_format_const_layer_format_type, conv2d_136_t_out_0_ptr_s8, 1, 512, conv2d_136_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(136, 1, {(stai_ptr) conv2d_136_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_136 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_137_pad_before */
  {
      const ai_ptr conv2d_137_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 145024);
    ai_ptr conv2d_137_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 202624);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(137, 1, {(stai_ptr) conv2d_137_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_137_pad_before_t_in_0_ptr_const_ptr, conv2d_137_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_137_pad_before_v_pad_constant_value_const_s8), conv2d_137_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_137_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(137, 1, {(stai_ptr) conv2d_137_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_137_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_137 */
  {
      const ai_i8* conv2d_137_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 202624);
    const ai_i8* conv2d_137_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 703220);
    const ai_i32* conv2d_137_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 703796);
    ai_i8* conv2d_137_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 92400);
    ai_i16* conv2d_137_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 87424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(137, 1, {(stai_ptr) conv2d_137_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_137_t_in_0_ptr_const_s8, conv2d_137_t_in_0_shape_w_const_u16, conv2d_137_t_in_0_shape_h_const_u16, conv2d_137_t_in_0_shape_ch_const_u16, conv2d_137_t_weight_0_ptr_const_s8, conv2d_137_l_stride_1_const_u16, conv2d_137_l_stride_0_const_u16, conv2d_137_t_weight_1_ptr_const_s32, conv2d_137_t_in_0_fmt_zero_const_s8, conv2d_137_t_out_0_fmt_zero_const_s8, conv2d_137_t_in_0_fmt_scale_const_f32, conv2d_137_t_out_0_fmt_scale_const_f32, conv2d_137_t_weight_0_fmt_scale_const_f32, conv2d_137_t_out_0_ptr_s8, conv2d_137_t_out_0_shape_w_const_u16, conv2d_137_t_out_0_shape_h_const_u16, 0, 4976, conv2d_137_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(137, 1, {(stai_ptr) conv2d_137_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_137 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_138 */
  {
      const ai_i8* conv2d_138_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 92400);
    const ai_i8* conv2d_138_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 704052);
    const ai_i32* conv2d_138_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 708148);
    ai_i8* conv2d_138_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 150000);
    ai_i16* conv2d_138_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(138, 1, {(stai_ptr) conv2d_138_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_138_t_in_0_ptr_const_s8, conv2d_138_t_in_0_shape_w_const_u16, conv2d_138_t_in_0_shape_h_const_u16, conv2d_138_l_stride_1_const_u16, conv2d_138_l_stride_0_const_u16, conv2d_138_t_in_0_shape_ch_const_u16, conv2d_138_t_weight_0_ptr_const_s8, conv2d_138_t_out_0_shape_ch_const_u16, conv2d_138_t_weight_1_ptr_const_s32, conv2d_138_t_in_0_fmt_zero_const_s8, conv2d_138_t_out_0_fmt_zero_const_s8, conv2d_138_t_in_0_fmt_scale_const_f32, conv2d_138_t_out_0_fmt_scale_const_f32, conv2d_138_t_weight_0_fmt_scale_const_f32, conv2d_138_l_out_ch_format_const_layer_format_type, conv2d_138_t_out_0_ptr_s8, 1, 512, conv2d_138_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(138, 1, {(stai_ptr) conv2d_138_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_138 */
  /* LITE_KERNEL_SECTION BEGIN concat_140 */
  {
    
  forward_lite_concat_concat_140(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_140 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_141 */
  {
      const ai_i8* conv2d_141_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 207600);
    const ai_i8* conv2d_141_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 708404);
    const ai_i32* conv2d_141_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 724788);
    ai_i8* conv2d_141_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 836512);
    ai_i16* conv2d_141_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(141, 1, {(stai_ptr) conv2d_141_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_141_t_in_0_ptr_const_s8, conv2d_141_t_in_0_shape_w_const_u16, conv2d_141_t_in_0_shape_h_const_u16, conv2d_141_l_stride_1_const_u16, conv2d_141_l_stride_0_const_u16, conv2d_141_t_in_0_shape_ch_const_u16, conv2d_141_t_weight_0_ptr_const_s8, conv2d_141_t_out_0_shape_ch_const_u16, conv2d_141_t_weight_1_ptr_const_s32, conv2d_141_t_in_0_fmt_zero_const_s8, conv2d_141_t_out_0_fmt_zero_const_s8, conv2d_141_t_in_0_fmt_scale_const_f32, conv2d_141_t_out_0_fmt_scale_const_f32, conv2d_141_t_weight_0_fmt_scale_const_f32, conv2d_141_l_out_ch_format_const_layer_format_type, conv2d_141_t_out_0_ptr_s8, 1, 1024, conv2d_141_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(141, 1, {(stai_ptr) conv2d_141_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_141 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_142 */
  {
      const ai_i8* conv2d_142_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 836512);
    const ai_i8* conv2d_142_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 725300);
    const ai_i32* conv2d_142_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 733492);
    ai_i8* conv2d_142_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 288000);
    ai_i16* conv2d_142_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 951712);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(142, 1, {(stai_ptr) conv2d_142_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_142_t_in_0_ptr_const_s8, conv2d_142_t_in_0_shape_w_const_u16, conv2d_142_t_in_0_shape_h_const_u16, conv2d_142_l_stride_1_const_u16, conv2d_142_l_stride_0_const_u16, conv2d_142_t_in_0_shape_ch_const_u16, conv2d_142_t_weight_0_ptr_const_s8, conv2d_142_t_out_0_shape_ch_const_u16, conv2d_142_t_weight_1_ptr_const_s32, conv2d_142_t_in_0_fmt_zero_const_s8, conv2d_142_t_out_0_fmt_zero_const_s8, conv2d_142_t_in_0_fmt_scale_const_f32, conv2d_142_t_out_0_fmt_scale_const_f32, conv2d_142_t_weight_0_fmt_scale_const_f32, conv2d_142_l_out_ch_format_const_layer_format_type, conv2d_142_t_out_0_ptr_s8, 1, 512, conv2d_142_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(142, 1, {(stai_ptr) conv2d_142_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_142 */
  /* LITE_KERNEL_SECTION BEGIN resize_143 */
  {
    
  forward_lite_upsample_nearest_resize_143(net_ctx);
  }
  /* LITE_KERNEL_SECTION END resize_143 */
  /* LITE_KERNEL_SECTION BEGIN concat_144 */
  {
    
  forward_lite_concat_concat_144(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_144 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_155 */
  {
      const ai_i8* conv2d_155_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 576000);
    const ai_i8* conv2d_155_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 733748);
    const ai_i32* conv2d_155_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 737844);
    ai_i8* conv2d_155_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 29824);
    ai_i16* conv2d_155_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(155, 1, {(stai_ptr) conv2d_155_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_155_t_in_0_ptr_const_s8, conv2d_155_t_in_0_shape_w_const_u16, conv2d_155_t_in_0_shape_h_const_u16, conv2d_155_l_stride_1_const_u16, conv2d_155_l_stride_0_const_u16, conv2d_155_t_in_0_shape_ch_const_u16, conv2d_155_t_weight_0_ptr_const_s8, conv2d_155_t_out_0_shape_ch_const_u16, conv2d_155_t_weight_1_ptr_const_s32, conv2d_155_t_in_0_fmt_zero_const_s8, conv2d_155_t_out_0_fmt_zero_const_s8, conv2d_155_t_in_0_fmt_scale_const_f32, conv2d_155_t_out_0_fmt_scale_const_f32, conv2d_155_t_weight_0_fmt_scale_const_f32, conv2d_155_l_out_ch_format_const_layer_format_type, conv2d_155_t_out_0_ptr_s8, 1, 256, conv2d_155_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(155, 1, {(stai_ptr) conv2d_155_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_155 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_145 */
  {
      const ai_i8* conv2d_145_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 576000);
    const ai_i8* conv2d_145_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 737972);
    const ai_i32* conv2d_145_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 742068);
    ai_i8* conv2d_145_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    ai_i16* conv2d_145_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(145, 1, {(stai_ptr) conv2d_145_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_145_t_in_0_ptr_const_s8, conv2d_145_t_in_0_shape_w_const_u16, conv2d_145_t_in_0_shape_h_const_u16, conv2d_145_l_stride_1_const_u16, conv2d_145_l_stride_0_const_u16, conv2d_145_t_in_0_shape_ch_const_u16, conv2d_145_t_weight_0_ptr_const_s8, conv2d_145_t_out_0_shape_ch_const_u16, conv2d_145_t_weight_1_ptr_const_s32, conv2d_145_t_in_0_fmt_zero_const_s8, conv2d_145_t_out_0_fmt_zero_const_s8, conv2d_145_t_in_0_fmt_scale_const_f32, conv2d_145_t_out_0_fmt_scale_const_f32, conv2d_145_t_weight_0_fmt_scale_const_f32, conv2d_145_l_out_ch_format_const_layer_format_type, conv2d_145_t_out_0_ptr_s8, 1, 256, conv2d_145_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(145, 1, {(stai_ptr) conv2d_145_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_145 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_146 */
  {
      const ai_i8* conv2d_146_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    const ai_i8* conv2d_146_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 742196);
    const ai_i32* conv2d_146_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 743220);
    ai_i8* conv2d_146_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    ai_i16* conv2d_146_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(146, 1, {(stai_ptr) conv2d_146_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_146_t_in_0_ptr_const_s8, conv2d_146_t_in_0_shape_w_const_u16, conv2d_146_t_in_0_shape_h_const_u16, conv2d_146_l_stride_1_const_u16, conv2d_146_l_stride_0_const_u16, conv2d_146_t_in_0_shape_ch_const_u16, conv2d_146_t_weight_0_ptr_const_s8, conv2d_146_t_out_0_shape_ch_const_u16, conv2d_146_t_weight_1_ptr_const_s32, conv2d_146_t_in_0_fmt_zero_const_s8, conv2d_146_t_out_0_fmt_zero_const_s8, conv2d_146_t_in_0_fmt_scale_const_f32, conv2d_146_t_out_0_fmt_scale_const_f32, conv2d_146_t_weight_0_fmt_scale_const_f32, conv2d_146_l_out_ch_format_const_layer_format_type, conv2d_146_t_out_0_ptr_s8, 1, 256, conv2d_146_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(146, 1, {(stai_ptr) conv2d_146_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_146 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_147_pad_before */
  {
      const ai_ptr conv2d_147_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 345600);
    ai_ptr conv2d_147_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 145024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(147, 1, {(stai_ptr) conv2d_147_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_147_pad_before_t_in_0_ptr_const_ptr, conv2d_147_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_147_pad_before_v_pad_constant_value_const_s8), conv2d_147_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_147_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(147, 1, {(stai_ptr) conv2d_147_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_147_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_147 */
  {
      const ai_i8* conv2d_147_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    const ai_i8* conv2d_147_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 743348);
    const ai_i32* conv2d_147_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 743636);
    ai_i8* conv2d_147_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    ai_i16* conv2d_147_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 268032);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(147, 1, {(stai_ptr) conv2d_147_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_147_t_in_0_ptr_const_s8, conv2d_147_t_in_0_shape_w_const_u16, conv2d_147_t_in_0_shape_h_const_u16, conv2d_147_t_in_0_shape_ch_const_u16, conv2d_147_t_weight_0_ptr_const_s8, conv2d_147_l_stride_1_const_u16, conv2d_147_l_stride_0_const_u16, conv2d_147_t_weight_1_ptr_const_s32, conv2d_147_t_in_0_fmt_zero_const_s8, conv2d_147_t_out_0_fmt_zero_const_s8, conv2d_147_t_in_0_fmt_scale_const_f32, conv2d_147_t_out_0_fmt_scale_const_f32, conv2d_147_t_weight_0_fmt_scale_const_f32, conv2d_147_t_out_0_ptr_s8, conv2d_147_t_out_0_shape_w_const_u16, conv2d_147_t_out_0_shape_h_const_u16, 0, 4720, conv2d_147_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(147, 1, {(stai_ptr) conv2d_147_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_147 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_148 */
  {
      const ai_i8* conv2d_148_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    const ai_i8* conv2d_148_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 743764);
    const ai_i32* conv2d_148_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 744788);
    ai_i8* conv2d_148_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    ai_i16* conv2d_148_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(148, 1, {(stai_ptr) conv2d_148_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_148_t_in_0_ptr_const_s8, conv2d_148_t_in_0_shape_w_const_u16, conv2d_148_t_in_0_shape_h_const_u16, conv2d_148_l_stride_1_const_u16, conv2d_148_l_stride_0_const_u16, conv2d_148_t_in_0_shape_ch_const_u16, conv2d_148_t_weight_0_ptr_const_s8, conv2d_148_t_out_0_shape_ch_const_u16, conv2d_148_t_weight_1_ptr_const_s32, conv2d_148_t_in_0_fmt_zero_const_s8, conv2d_148_t_out_0_fmt_zero_const_s8, conv2d_148_t_in_0_fmt_scale_const_f32, conv2d_148_t_out_0_fmt_scale_const_f32, conv2d_148_t_weight_0_fmt_scale_const_f32, conv2d_148_l_out_ch_format_const_layer_format_type, conv2d_148_t_out_0_ptr_s8, 1, 256, conv2d_148_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(148, 1, {(stai_ptr) conv2d_148_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_148 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_149 */
  {
      const ai_i8* conv2d_149_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    const ai_i8* conv2d_149_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 744916);
    const ai_i32* conv2d_149_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 745940);
    ai_i8* conv2d_149_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    ai_i16* conv2d_149_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(149, 1, {(stai_ptr) conv2d_149_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_149_t_in_0_ptr_const_s8, conv2d_149_t_in_0_shape_w_const_u16, conv2d_149_t_in_0_shape_h_const_u16, conv2d_149_l_stride_1_const_u16, conv2d_149_l_stride_0_const_u16, conv2d_149_t_in_0_shape_ch_const_u16, conv2d_149_t_weight_0_ptr_const_s8, conv2d_149_t_out_0_shape_ch_const_u16, conv2d_149_t_weight_1_ptr_const_s32, conv2d_149_t_in_0_fmt_zero_const_s8, conv2d_149_t_out_0_fmt_zero_const_s8, conv2d_149_t_in_0_fmt_scale_const_f32, conv2d_149_t_out_0_fmt_scale_const_f32, conv2d_149_t_weight_0_fmt_scale_const_f32, conv2d_149_l_out_ch_format_const_layer_format_type, conv2d_149_t_out_0_ptr_s8, 1, 256, conv2d_149_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(149, 1, {(stai_ptr) conv2d_149_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_149 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_150_pad_before */
  {
      const ai_ptr conv2d_150_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 345600);
    ai_ptr conv2d_150_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 145024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(150, 1, {(stai_ptr) conv2d_150_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_150_pad_before_t_in_0_ptr_const_ptr, conv2d_150_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_150_pad_before_v_pad_constant_value_const_s8), conv2d_150_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_150_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(150, 1, {(stai_ptr) conv2d_150_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_150_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_150 */
  {
      const ai_i8* conv2d_150_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    const ai_i8* conv2d_150_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 746068);
    const ai_i32* conv2d_150_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 746356);
    ai_i8* conv2d_150_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    ai_i16* conv2d_150_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 268032);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(150, 1, {(stai_ptr) conv2d_150_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_150_t_in_0_ptr_const_s8, conv2d_150_t_in_0_shape_w_const_u16, conv2d_150_t_in_0_shape_h_const_u16, conv2d_150_t_in_0_shape_ch_const_u16, conv2d_150_t_weight_0_ptr_const_s8, conv2d_150_l_stride_1_const_u16, conv2d_150_l_stride_0_const_u16, conv2d_150_t_weight_1_ptr_const_s32, conv2d_150_t_in_0_fmt_zero_const_s8, conv2d_150_t_out_0_fmt_zero_const_s8, conv2d_150_t_in_0_fmt_scale_const_f32, conv2d_150_t_out_0_fmt_scale_const_f32, conv2d_150_t_weight_0_fmt_scale_const_f32, conv2d_150_t_out_0_ptr_s8, conv2d_150_t_out_0_shape_w_const_u16, conv2d_150_t_out_0_shape_h_const_u16, 0, 4720, conv2d_150_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(150, 1, {(stai_ptr) conv2d_150_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_150 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_151 */
  {
      const ai_i8* conv2d_151_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    const ai_i8* conv2d_151_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 746484);
    const ai_i32* conv2d_151_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 747508);
    ai_i8* conv2d_151_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    ai_i16* conv2d_151_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(151, 1, {(stai_ptr) conv2d_151_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_151_t_in_0_ptr_const_s8, conv2d_151_t_in_0_shape_w_const_u16, conv2d_151_t_in_0_shape_h_const_u16, conv2d_151_l_stride_1_const_u16, conv2d_151_l_stride_0_const_u16, conv2d_151_t_in_0_shape_ch_const_u16, conv2d_151_t_weight_0_ptr_const_s8, conv2d_151_t_out_0_shape_ch_const_u16, conv2d_151_t_weight_1_ptr_const_s32, conv2d_151_t_in_0_fmt_zero_const_s8, conv2d_151_t_out_0_fmt_zero_const_s8, conv2d_151_t_in_0_fmt_scale_const_f32, conv2d_151_t_out_0_fmt_scale_const_f32, conv2d_151_t_weight_0_fmt_scale_const_f32, conv2d_151_l_out_ch_format_const_layer_format_type, conv2d_151_t_out_0_ptr_s8, 1, 256, conv2d_151_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(151, 1, {(stai_ptr) conv2d_151_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_151 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_152 */
  {
      const ai_i8* conv2d_152_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    const ai_i8* conv2d_152_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 747636);
    const ai_i32* conv2d_152_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 748660);
    ai_i8* conv2d_152_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    ai_i16* conv2d_152_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(152, 1, {(stai_ptr) conv2d_152_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_152_t_in_0_ptr_const_s8, conv2d_152_t_in_0_shape_w_const_u16, conv2d_152_t_in_0_shape_h_const_u16, conv2d_152_l_stride_1_const_u16, conv2d_152_l_stride_0_const_u16, conv2d_152_t_in_0_shape_ch_const_u16, conv2d_152_t_weight_0_ptr_const_s8, conv2d_152_t_out_0_shape_ch_const_u16, conv2d_152_t_weight_1_ptr_const_s32, conv2d_152_t_in_0_fmt_zero_const_s8, conv2d_152_t_out_0_fmt_zero_const_s8, conv2d_152_t_in_0_fmt_scale_const_f32, conv2d_152_t_out_0_fmt_scale_const_f32, conv2d_152_t_weight_0_fmt_scale_const_f32, conv2d_152_l_out_ch_format_const_layer_format_type, conv2d_152_t_out_0_ptr_s8, 1, 256, conv2d_152_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(152, 1, {(stai_ptr) conv2d_152_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_152 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_153_pad_before */
  {
      const ai_ptr conv2d_153_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 345600);
    ai_ptr conv2d_153_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 145024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(153, 1, {(stai_ptr) conv2d_153_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_153_pad_before_t_in_0_ptr_const_ptr, conv2d_153_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_153_pad_before_v_pad_constant_value_const_s8), conv2d_153_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_153_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(1984), (ai_i32)(1984), (ai_i32)(32), (ai_i32)(32));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(153, 1, {(stai_ptr) conv2d_153_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_153_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_153 */
  {
      const ai_i8* conv2d_153_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    const ai_i8* conv2d_153_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 748788);
    const ai_i32* conv2d_153_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 749076);
    ai_i8* conv2d_153_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    ai_i16* conv2d_153_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 268032);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(153, 1, {(stai_ptr) conv2d_153_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_153_t_in_0_ptr_const_s8, conv2d_153_t_in_0_shape_w_const_u16, conv2d_153_t_in_0_shape_h_const_u16, conv2d_153_t_in_0_shape_ch_const_u16, conv2d_153_t_weight_0_ptr_const_s8, conv2d_153_l_stride_1_const_u16, conv2d_153_l_stride_0_const_u16, conv2d_153_t_weight_1_ptr_const_s32, conv2d_153_t_in_0_fmt_zero_const_s8, conv2d_153_t_out_0_fmt_zero_const_s8, conv2d_153_t_in_0_fmt_scale_const_f32, conv2d_153_t_out_0_fmt_scale_const_f32, conv2d_153_t_weight_0_fmt_scale_const_f32, conv2d_153_t_out_0_ptr_s8, conv2d_153_t_out_0_shape_w_const_u16, conv2d_153_t_out_0_shape_h_const_u16, 0, 4720, conv2d_153_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(153, 1, {(stai_ptr) conv2d_153_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_153 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_154 */
  {
      const ai_i8* conv2d_154_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    const ai_i8* conv2d_154_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 749204);
    const ai_i32* conv2d_154_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 750228);
    ai_i8* conv2d_154_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 145024);
    ai_i16* conv2d_154_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(154, 1, {(stai_ptr) conv2d_154_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_154_t_in_0_ptr_const_s8, conv2d_154_t_in_0_shape_w_const_u16, conv2d_154_t_in_0_shape_h_const_u16, conv2d_154_l_stride_1_const_u16, conv2d_154_l_stride_0_const_u16, conv2d_154_t_in_0_shape_ch_const_u16, conv2d_154_t_weight_0_ptr_const_s8, conv2d_154_t_out_0_shape_ch_const_u16, conv2d_154_t_weight_1_ptr_const_s32, conv2d_154_t_in_0_fmt_zero_const_s8, conv2d_154_t_out_0_fmt_zero_const_s8, conv2d_154_t_in_0_fmt_scale_const_f32, conv2d_154_t_out_0_fmt_scale_const_f32, conv2d_154_t_weight_0_fmt_scale_const_f32, conv2d_154_l_out_ch_format_const_layer_format_type, conv2d_154_t_out_0_ptr_s8, 1, 256, conv2d_154_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(154, 1, {(stai_ptr) conv2d_154_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_154 */
  /* LITE_KERNEL_SECTION BEGIN concat_156 */
  {
    
  forward_lite_concat_concat_156(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_156 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_157 */
  {
      const ai_i8* conv2d_157_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    const ai_i8* conv2d_157_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 750356);
    const ai_i32* conv2d_157_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 754452);
    ai_i8* conv2d_157_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 29824);
    ai_i16* conv2d_157_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(157, 1, {(stai_ptr) conv2d_157_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_157_t_in_0_ptr_const_s8, conv2d_157_t_in_0_shape_w_const_u16, conv2d_157_t_in_0_shape_h_const_u16, conv2d_157_l_stride_1_const_u16, conv2d_157_l_stride_0_const_u16, conv2d_157_t_in_0_shape_ch_const_u16, conv2d_157_t_weight_0_ptr_const_s8, conv2d_157_t_out_0_shape_ch_const_u16, conv2d_157_t_weight_1_ptr_const_s32, conv2d_157_t_in_0_fmt_zero_const_s8, conv2d_157_t_out_0_fmt_zero_const_s8, conv2d_157_t_in_0_fmt_scale_const_f32, conv2d_157_t_out_0_fmt_scale_const_f32, conv2d_157_t_weight_0_fmt_scale_const_f32, conv2d_157_l_out_ch_format_const_layer_format_type, conv2d_157_t_out_0_ptr_s8, 1, 512, conv2d_157_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(157, 1, {(stai_ptr) conv2d_157_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_157 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_172_pad_before */
  {
      const ai_ptr conv2d_172_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 29824);
    ai_ptr conv2d_172_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 345600);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(172, 1, {(stai_ptr) conv2d_172_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_172_pad_before_t_in_0_ptr_const_ptr, conv2d_172_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_172_pad_before_v_pad_constant_value_const_s8), conv2d_172_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_172_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(0), (ai_i32)(7936), (ai_i32)(0), (ai_i32)(128));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(172, 1, {(stai_ptr) conv2d_172_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_172_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_172 */
  {
      const ai_i8* conv2d_172_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    const ai_i8* conv2d_172_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 754708);
    const ai_i32* conv2d_172_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 755284);
    ai_i8* conv2d_172_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 591616);
    ai_i16* conv2d_172_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 260224);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(172, 1, {(stai_ptr) conv2d_172_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_172_t_in_0_ptr_const_s8, conv2d_172_t_in_0_shape_w_const_u16, conv2d_172_t_in_0_shape_h_const_u16, conv2d_172_t_in_0_shape_ch_const_u16, conv2d_172_t_weight_0_ptr_const_s8, conv2d_172_l_stride_1_const_u16, conv2d_172_l_stride_0_const_u16, conv2d_172_t_weight_1_ptr_const_s32, conv2d_172_t_in_0_fmt_zero_const_s8, conv2d_172_t_out_0_fmt_zero_const_s8, conv2d_172_t_in_0_fmt_scale_const_f32, conv2d_172_t_out_0_fmt_scale_const_f32, conv2d_172_t_weight_0_fmt_scale_const_f32, conv2d_172_t_out_0_ptr_s8, conv2d_172_t_out_0_shape_w_const_u16, conv2d_172_t_out_0_shape_h_const_u16, 0, 4976, conv2d_172_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(172, 1, {(stai_ptr) conv2d_172_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_172 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_173 */
  {
      const ai_i8* conv2d_173_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 591616);
    const ai_i8* conv2d_173_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 755540);
    const ai_i32* conv2d_173_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 759636);
    ai_i8* conv2d_173_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 345600);
    ai_i16* conv2d_173_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(173, 1, {(stai_ptr) conv2d_173_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_173_t_in_0_ptr_const_s8, conv2d_173_t_in_0_shape_w_const_u16, conv2d_173_t_in_0_shape_h_const_u16, conv2d_173_l_stride_1_const_u16, conv2d_173_l_stride_0_const_u16, conv2d_173_t_in_0_shape_ch_const_u16, conv2d_173_t_weight_0_ptr_const_s8, conv2d_173_t_out_0_shape_ch_const_u16, conv2d_173_t_weight_1_ptr_const_s32, conv2d_173_t_in_0_fmt_zero_const_s8, conv2d_173_t_out_0_fmt_zero_const_s8, conv2d_173_t_in_0_fmt_scale_const_f32, conv2d_173_t_out_0_fmt_scale_const_f32, conv2d_173_t_weight_0_fmt_scale_const_f32, conv2d_173_l_out_ch_format_const_layer_format_type, conv2d_173_t_out_0_ptr_s8, 1, 512, conv2d_173_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(173, 1, {(stai_ptr) conv2d_173_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_173 */
  /* LITE_KERNEL_SECTION BEGIN concat_174 */
  {
    
  forward_lite_concat_concat_174(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_174 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_185 */
  {
      const ai_i8* conv2d_185_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 403200);
    const ai_i8* conv2d_185_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 759892);
    const ai_i32* conv2d_185_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 768084);
    ai_i8* conv2d_185_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    ai_i16* conv2d_185_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(185, 1, {(stai_ptr) conv2d_185_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_185_t_in_0_ptr_const_s8, conv2d_185_t_in_0_shape_w_const_u16, conv2d_185_t_in_0_shape_h_const_u16, conv2d_185_l_stride_1_const_u16, conv2d_185_l_stride_0_const_u16, conv2d_185_t_in_0_shape_ch_const_u16, conv2d_185_t_weight_0_ptr_const_s8, conv2d_185_t_out_0_shape_ch_const_u16, conv2d_185_t_weight_1_ptr_const_s32, conv2d_185_t_in_0_fmt_zero_const_s8, conv2d_185_t_out_0_fmt_zero_const_s8, conv2d_185_t_in_0_fmt_scale_const_f32, conv2d_185_t_out_0_fmt_scale_const_f32, conv2d_185_t_weight_0_fmt_scale_const_f32, conv2d_185_l_out_ch_format_const_layer_format_type, conv2d_185_t_out_0_ptr_s8, 1, 512, conv2d_185_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(185, 1, {(stai_ptr) conv2d_185_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_185 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_175 */
  {
      const ai_i8* conv2d_175_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 403200);
    const ai_i8* conv2d_175_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 768340);
    const ai_i32* conv2d_175_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 776532);
    ai_i8* conv2d_175_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    ai_i16* conv2d_175_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(175, 1, {(stai_ptr) conv2d_175_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_175_t_in_0_ptr_const_s8, conv2d_175_t_in_0_shape_w_const_u16, conv2d_175_t_in_0_shape_h_const_u16, conv2d_175_l_stride_1_const_u16, conv2d_175_l_stride_0_const_u16, conv2d_175_t_in_0_shape_ch_const_u16, conv2d_175_t_weight_0_ptr_const_s8, conv2d_175_t_out_0_shape_ch_const_u16, conv2d_175_t_weight_1_ptr_const_s32, conv2d_175_t_in_0_fmt_zero_const_s8, conv2d_175_t_out_0_fmt_zero_const_s8, conv2d_175_t_in_0_fmt_scale_const_f32, conv2d_175_t_out_0_fmt_scale_const_f32, conv2d_175_t_weight_0_fmt_scale_const_f32, conv2d_175_l_out_ch_format_const_layer_format_type, conv2d_175_t_out_0_ptr_s8, 1, 512, conv2d_175_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(175, 1, {(stai_ptr) conv2d_175_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_175 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_176 */
  {
      const ai_i8* conv2d_176_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    const ai_i8* conv2d_176_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 776788);
    const ai_i32* conv2d_176_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 780884);
    ai_i8* conv2d_176_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    ai_i16* conv2d_176_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(176, 1, {(stai_ptr) conv2d_176_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_176_t_in_0_ptr_const_s8, conv2d_176_t_in_0_shape_w_const_u16, conv2d_176_t_in_0_shape_h_const_u16, conv2d_176_l_stride_1_const_u16, conv2d_176_l_stride_0_const_u16, conv2d_176_t_in_0_shape_ch_const_u16, conv2d_176_t_weight_0_ptr_const_s8, conv2d_176_t_out_0_shape_ch_const_u16, conv2d_176_t_weight_1_ptr_const_s32, conv2d_176_t_in_0_fmt_zero_const_s8, conv2d_176_t_out_0_fmt_zero_const_s8, conv2d_176_t_in_0_fmt_scale_const_f32, conv2d_176_t_out_0_fmt_scale_const_f32, conv2d_176_t_weight_0_fmt_scale_const_f32, conv2d_176_l_out_ch_format_const_layer_format_type, conv2d_176_t_out_0_ptr_s8, 1, 512, conv2d_176_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(176, 1, {(stai_ptr) conv2d_176_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_176 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_177_pad_before */
  {
      const ai_ptr conv2d_177_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 375424);
    ai_ptr conv2d_177_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 433024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(177, 1, {(stai_ptr) conv2d_177_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_177_pad_before_t_in_0_ptr_const_ptr, conv2d_177_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_177_pad_before_v_pad_constant_value_const_s8), conv2d_177_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_177_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(177, 1, {(stai_ptr) conv2d_177_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_177_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_177 */
  {
      const ai_i8* conv2d_177_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 433024);
    const ai_i8* conv2d_177_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 781140);
    const ai_i32* conv2d_177_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 781716);
    ai_i8* conv2d_177_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 322800);
    ai_i16* conv2d_177_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 317824);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(177, 1, {(stai_ptr) conv2d_177_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_177_t_in_0_ptr_const_s8, conv2d_177_t_in_0_shape_w_const_u16, conv2d_177_t_in_0_shape_h_const_u16, conv2d_177_t_in_0_shape_ch_const_u16, conv2d_177_t_weight_0_ptr_const_s8, conv2d_177_l_stride_1_const_u16, conv2d_177_l_stride_0_const_u16, conv2d_177_t_weight_1_ptr_const_s32, conv2d_177_t_in_0_fmt_zero_const_s8, conv2d_177_t_out_0_fmt_zero_const_s8, conv2d_177_t_in_0_fmt_scale_const_f32, conv2d_177_t_out_0_fmt_scale_const_f32, conv2d_177_t_weight_0_fmt_scale_const_f32, conv2d_177_t_out_0_ptr_s8, conv2d_177_t_out_0_shape_w_const_u16, conv2d_177_t_out_0_shape_h_const_u16, 0, 4976, conv2d_177_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(177, 1, {(stai_ptr) conv2d_177_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_177 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_178 */
  {
      const ai_i8* conv2d_178_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 322800);
    const ai_i8* conv2d_178_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 781972);
    const ai_i32* conv2d_178_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 786068);
    ai_i8* conv2d_178_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 380400);
    ai_i16* conv2d_178_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(178, 1, {(stai_ptr) conv2d_178_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_178_t_in_0_ptr_const_s8, conv2d_178_t_in_0_shape_w_const_u16, conv2d_178_t_in_0_shape_h_const_u16, conv2d_178_l_stride_1_const_u16, conv2d_178_l_stride_0_const_u16, conv2d_178_t_in_0_shape_ch_const_u16, conv2d_178_t_weight_0_ptr_const_s8, conv2d_178_t_out_0_shape_ch_const_u16, conv2d_178_t_weight_1_ptr_const_s32, conv2d_178_t_in_0_fmt_zero_const_s8, conv2d_178_t_out_0_fmt_zero_const_s8, conv2d_178_t_in_0_fmt_scale_const_f32, conv2d_178_t_out_0_fmt_scale_const_f32, conv2d_178_t_weight_0_fmt_scale_const_f32, conv2d_178_l_out_ch_format_const_layer_format_type, conv2d_178_t_out_0_ptr_s8, 1, 512, conv2d_178_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(178, 1, {(stai_ptr) conv2d_178_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_178 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_179 */
  {
      const ai_i8* conv2d_179_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 380400);
    const ai_i8* conv2d_179_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 786324);
    const ai_i32* conv2d_179_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 790420);
    ai_i8* conv2d_179_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    ai_i16* conv2d_179_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(179, 1, {(stai_ptr) conv2d_179_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_179_t_in_0_ptr_const_s8, conv2d_179_t_in_0_shape_w_const_u16, conv2d_179_t_in_0_shape_h_const_u16, conv2d_179_l_stride_1_const_u16, conv2d_179_l_stride_0_const_u16, conv2d_179_t_in_0_shape_ch_const_u16, conv2d_179_t_weight_0_ptr_const_s8, conv2d_179_t_out_0_shape_ch_const_u16, conv2d_179_t_weight_1_ptr_const_s32, conv2d_179_t_in_0_fmt_zero_const_s8, conv2d_179_t_out_0_fmt_zero_const_s8, conv2d_179_t_in_0_fmt_scale_const_f32, conv2d_179_t_out_0_fmt_scale_const_f32, conv2d_179_t_weight_0_fmt_scale_const_f32, conv2d_179_l_out_ch_format_const_layer_format_type, conv2d_179_t_out_0_ptr_s8, 1, 512, conv2d_179_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(179, 1, {(stai_ptr) conv2d_179_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_179 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_180_pad_before */
  {
      const ai_ptr conv2d_180_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 317824);
    ai_ptr conv2d_180_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 375424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(180, 1, {(stai_ptr) conv2d_180_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_180_pad_before_t_in_0_ptr_const_ptr, conv2d_180_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_180_pad_before_v_pad_constant_value_const_s8), conv2d_180_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_180_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(180, 1, {(stai_ptr) conv2d_180_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_180_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_180 */
  {
      const ai_i8* conv2d_180_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    const ai_i8* conv2d_180_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 790676);
    const ai_i32* conv2d_180_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 791252);
    ai_i8* conv2d_180_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 440960);
    ai_i16* conv2d_180_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 317824);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(180, 1, {(stai_ptr) conv2d_180_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_180_t_in_0_ptr_const_s8, conv2d_180_t_in_0_shape_w_const_u16, conv2d_180_t_in_0_shape_h_const_u16, conv2d_180_t_in_0_shape_ch_const_u16, conv2d_180_t_weight_0_ptr_const_s8, conv2d_180_l_stride_1_const_u16, conv2d_180_l_stride_0_const_u16, conv2d_180_t_weight_1_ptr_const_s32, conv2d_180_t_in_0_fmt_zero_const_s8, conv2d_180_t_out_0_fmt_zero_const_s8, conv2d_180_t_in_0_fmt_scale_const_f32, conv2d_180_t_out_0_fmt_scale_const_f32, conv2d_180_t_weight_0_fmt_scale_const_f32, conv2d_180_t_out_0_ptr_s8, conv2d_180_t_out_0_shape_w_const_u16, conv2d_180_t_out_0_shape_h_const_u16, 0, 4976, conv2d_180_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(180, 1, {(stai_ptr) conv2d_180_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_180 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_181 */
  {
      const ai_i8* conv2d_181_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 440960);
    const ai_i8* conv2d_181_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 791508);
    const ai_i32* conv2d_181_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 795604);
    ai_i8* conv2d_181_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    ai_i16* conv2d_181_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(181, 1, {(stai_ptr) conv2d_181_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_181_t_in_0_ptr_const_s8, conv2d_181_t_in_0_shape_w_const_u16, conv2d_181_t_in_0_shape_h_const_u16, conv2d_181_l_stride_1_const_u16, conv2d_181_l_stride_0_const_u16, conv2d_181_t_in_0_shape_ch_const_u16, conv2d_181_t_weight_0_ptr_const_s8, conv2d_181_t_out_0_shape_ch_const_u16, conv2d_181_t_weight_1_ptr_const_s32, conv2d_181_t_in_0_fmt_zero_const_s8, conv2d_181_t_out_0_fmt_zero_const_s8, conv2d_181_t_in_0_fmt_scale_const_f32, conv2d_181_t_out_0_fmt_scale_const_f32, conv2d_181_t_weight_0_fmt_scale_const_f32, conv2d_181_l_out_ch_format_const_layer_format_type, conv2d_181_t_out_0_ptr_s8, 1, 512, conv2d_181_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(181, 1, {(stai_ptr) conv2d_181_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_181 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_182 */
  {
      const ai_i8* conv2d_182_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    const ai_i8* conv2d_182_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 795860);
    const ai_i32* conv2d_182_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 799956);
    ai_i8* conv2d_182_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    ai_i16* conv2d_182_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(182, 1, {(stai_ptr) conv2d_182_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_182_t_in_0_ptr_const_s8, conv2d_182_t_in_0_shape_w_const_u16, conv2d_182_t_in_0_shape_h_const_u16, conv2d_182_l_stride_1_const_u16, conv2d_182_l_stride_0_const_u16, conv2d_182_t_in_0_shape_ch_const_u16, conv2d_182_t_weight_0_ptr_const_s8, conv2d_182_t_out_0_shape_ch_const_u16, conv2d_182_t_weight_1_ptr_const_s32, conv2d_182_t_in_0_fmt_zero_const_s8, conv2d_182_t_out_0_fmt_zero_const_s8, conv2d_182_t_in_0_fmt_scale_const_f32, conv2d_182_t_out_0_fmt_scale_const_f32, conv2d_182_t_weight_0_fmt_scale_const_f32, conv2d_182_l_out_ch_format_const_layer_format_type, conv2d_182_t_out_0_ptr_s8, 1, 512, conv2d_182_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(182, 1, {(stai_ptr) conv2d_182_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_182 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_183_pad_before */
  {
      const ai_ptr conv2d_183_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 375424);
    ai_ptr conv2d_183_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 433024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(183, 1, {(stai_ptr) conv2d_183_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_183_pad_before_t_in_0_ptr_const_ptr, conv2d_183_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_183_pad_before_v_pad_constant_value_const_s8), conv2d_183_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_183_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(183, 1, {(stai_ptr) conv2d_183_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_183_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_183 */
  {
      const ai_i8* conv2d_183_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 433024);
    const ai_i8* conv2d_183_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 800212);
    const ai_i32* conv2d_183_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 800788);
    ai_i8* conv2d_183_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 322800);
    ai_i16* conv2d_183_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 317824);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(183, 1, {(stai_ptr) conv2d_183_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_183_t_in_0_ptr_const_s8, conv2d_183_t_in_0_shape_w_const_u16, conv2d_183_t_in_0_shape_h_const_u16, conv2d_183_t_in_0_shape_ch_const_u16, conv2d_183_t_weight_0_ptr_const_s8, conv2d_183_l_stride_1_const_u16, conv2d_183_l_stride_0_const_u16, conv2d_183_t_weight_1_ptr_const_s32, conv2d_183_t_in_0_fmt_zero_const_s8, conv2d_183_t_out_0_fmt_zero_const_s8, conv2d_183_t_in_0_fmt_scale_const_f32, conv2d_183_t_out_0_fmt_scale_const_f32, conv2d_183_t_weight_0_fmt_scale_const_f32, conv2d_183_t_out_0_ptr_s8, conv2d_183_t_out_0_shape_w_const_u16, conv2d_183_t_out_0_shape_h_const_u16, 0, 4976, conv2d_183_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(183, 1, {(stai_ptr) conv2d_183_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_183 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_184 */
  {
      const ai_i8* conv2d_184_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 322800);
    const ai_i8* conv2d_184_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 801044);
    const ai_i32* conv2d_184_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 805140);
    ai_i8* conv2d_184_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 380400);
    ai_i16* conv2d_184_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(184, 1, {(stai_ptr) conv2d_184_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_184_t_in_0_ptr_const_s8, conv2d_184_t_in_0_shape_w_const_u16, conv2d_184_t_in_0_shape_h_const_u16, conv2d_184_l_stride_1_const_u16, conv2d_184_l_stride_0_const_u16, conv2d_184_t_in_0_shape_ch_const_u16, conv2d_184_t_weight_0_ptr_const_s8, conv2d_184_t_out_0_shape_ch_const_u16, conv2d_184_t_weight_1_ptr_const_s32, conv2d_184_t_in_0_fmt_zero_const_s8, conv2d_184_t_out_0_fmt_zero_const_s8, conv2d_184_t_in_0_fmt_scale_const_f32, conv2d_184_t_out_0_fmt_scale_const_f32, conv2d_184_t_weight_0_fmt_scale_const_f32, conv2d_184_l_out_ch_format_const_layer_format_type, conv2d_184_t_out_0_ptr_s8, 1, 512, conv2d_184_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(184, 1, {(stai_ptr) conv2d_184_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_184 */
  /* LITE_KERNEL_SECTION BEGIN concat_186 */
  {
    
  forward_lite_concat_concat_186(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_186 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_187 */
  {
      const ai_i8* conv2d_187_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 438000);
    const ai_i8* conv2d_187_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 805396);
    const ai_i32* conv2d_187_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 821780);
    ai_i8* conv2d_187_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    ai_i16* conv2d_187_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(187, 1, {(stai_ptr) conv2d_187_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_187_t_in_0_ptr_const_s8, conv2d_187_t_in_0_shape_w_const_u16, conv2d_187_t_in_0_shape_h_const_u16, conv2d_187_l_stride_1_const_u16, conv2d_187_l_stride_0_const_u16, conv2d_187_t_in_0_shape_ch_const_u16, conv2d_187_t_weight_0_ptr_const_s8, conv2d_187_t_out_0_shape_ch_const_u16, conv2d_187_t_weight_1_ptr_const_s32, conv2d_187_t_in_0_fmt_zero_const_s8, conv2d_187_t_out_0_fmt_zero_const_s8, conv2d_187_t_in_0_fmt_scale_const_f32, conv2d_187_t_out_0_fmt_scale_const_f32, conv2d_187_t_weight_0_fmt_scale_const_f32, conv2d_187_l_out_ch_format_const_layer_format_type, conv2d_187_t_out_0_ptr_s8, 1, 1024, conv2d_187_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(187, 1, {(stai_ptr) conv2d_187_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_187 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_202_pad_before */
  {
      const ai_ptr conv2d_202_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 260224);
    ai_ptr conv2d_202_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 375424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(202, 1, {(stai_ptr) conv2d_202_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_202_pad_before_t_in_0_ptr_const_ptr, conv2d_202_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_202_pad_before_v_pad_constant_value_const_s8), conv2d_202_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_202_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(0), (ai_i32)(8192), (ai_i32)(0), (ai_i32)(256));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(202, 1, {(stai_ptr) conv2d_202_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_202_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_202 */
  {
      const ai_i8* conv2d_202_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    const ai_i8* conv2d_202_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 822292);
    const ai_i32* conv2d_202_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 823444);
    ai_i8* conv2d_202_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 511984);
    ai_i16* conv2d_202_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 506496);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(202, 1, {(stai_ptr) conv2d_202_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_202_t_in_0_ptr_const_s8, conv2d_202_t_in_0_shape_w_const_u16, conv2d_202_t_in_0_shape_h_const_u16, conv2d_202_t_in_0_shape_ch_const_u16, conv2d_202_t_weight_0_ptr_const_s8, conv2d_202_l_stride_1_const_u16, conv2d_202_l_stride_0_const_u16, conv2d_202_t_weight_1_ptr_const_s32, conv2d_202_t_in_0_fmt_zero_const_s8, conv2d_202_t_out_0_fmt_zero_const_s8, conv2d_202_t_in_0_fmt_scale_const_f32, conv2d_202_t_out_0_fmt_scale_const_f32, conv2d_202_t_weight_0_fmt_scale_const_f32, conv2d_202_t_out_0_ptr_s8, conv2d_202_t_out_0_shape_w_const_u16, conv2d_202_t_out_0_shape_h_const_u16, 0, 5488, conv2d_202_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(202, 1, {(stai_ptr) conv2d_202_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_202 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_203 */
  {
      const ai_i8* conv2d_203_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 511984);
    const ai_i8* conv2d_203_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 823956);
    const ai_i32* conv2d_203_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 840340);
    ai_i8* conv2d_203_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    ai_i16* conv2d_203_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(203, 1, {(stai_ptr) conv2d_203_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_203_t_in_0_ptr_const_s8, conv2d_203_t_in_0_shape_w_const_u16, conv2d_203_t_in_0_shape_h_const_u16, conv2d_203_l_stride_1_const_u16, conv2d_203_l_stride_0_const_u16, conv2d_203_t_in_0_shape_ch_const_u16, conv2d_203_t_weight_0_ptr_const_s8, conv2d_203_t_out_0_shape_ch_const_u16, conv2d_203_t_weight_1_ptr_const_s32, conv2d_203_t_in_0_fmt_zero_const_s8, conv2d_203_t_out_0_fmt_zero_const_s8, conv2d_203_t_in_0_fmt_scale_const_f32, conv2d_203_t_out_0_fmt_scale_const_f32, conv2d_203_t_weight_0_fmt_scale_const_f32, conv2d_203_l_out_ch_format_const_layer_format_type, conv2d_203_t_out_0_ptr_s8, 1, 1024, conv2d_203_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(203, 1, {(stai_ptr) conv2d_203_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_203 */
  /* LITE_KERNEL_SECTION BEGIN concat_204 */
  {
    
  forward_lite_concat_concat_204(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_204 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_215 */
  {
      const ai_i8* conv2d_215_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 404224);
    const ai_i8* conv2d_215_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 840852);
    const ai_i32* conv2d_215_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 873620);
    ai_i8* conv2d_215_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 1024);
    ai_i16* conv2d_215_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(215, 1, {(stai_ptr) conv2d_215_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_215_t_in_0_ptr_const_s8, conv2d_215_t_in_0_shape_w_const_u16, conv2d_215_t_in_0_shape_h_const_u16, conv2d_215_l_stride_1_const_u16, conv2d_215_l_stride_0_const_u16, conv2d_215_t_in_0_shape_ch_const_u16, conv2d_215_t_weight_0_ptr_const_s8, conv2d_215_t_out_0_shape_ch_const_u16, conv2d_215_t_weight_1_ptr_const_s32, conv2d_215_t_in_0_fmt_zero_const_s8, conv2d_215_t_out_0_fmt_zero_const_s8, conv2d_215_t_in_0_fmt_scale_const_f32, conv2d_215_t_out_0_fmt_scale_const_f32, conv2d_215_t_weight_0_fmt_scale_const_f32, conv2d_215_l_out_ch_format_const_layer_format_type, conv2d_215_t_out_0_ptr_s8, 1, 1024, conv2d_215_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(215, 1, {(stai_ptr) conv2d_215_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_215 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_205 */
  {
      const ai_i8* conv2d_205_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 404224);
    const ai_i8* conv2d_205_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 874132);
    const ai_i32* conv2d_205_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 906900);
    ai_i8* conv2d_205_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    ai_i16* conv2d_205_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(205, 1, {(stai_ptr) conv2d_205_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_205_t_in_0_ptr_const_s8, conv2d_205_t_in_0_shape_w_const_u16, conv2d_205_t_in_0_shape_h_const_u16, conv2d_205_l_stride_1_const_u16, conv2d_205_l_stride_0_const_u16, conv2d_205_t_in_0_shape_ch_const_u16, conv2d_205_t_weight_0_ptr_const_s8, conv2d_205_t_out_0_shape_ch_const_u16, conv2d_205_t_weight_1_ptr_const_s32, conv2d_205_t_in_0_fmt_zero_const_s8, conv2d_205_t_out_0_fmt_zero_const_s8, conv2d_205_t_in_0_fmt_scale_const_f32, conv2d_205_t_out_0_fmt_scale_const_f32, conv2d_205_t_weight_0_fmt_scale_const_f32, conv2d_205_l_out_ch_format_const_layer_format_type, conv2d_205_t_out_0_ptr_s8, 1, 1024, conv2d_205_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(205, 1, {(stai_ptr) conv2d_205_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_205 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_206 */
  {
      const ai_i8* conv2d_206_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    const ai_i8* conv2d_206_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 907412);
    const ai_i32* conv2d_206_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 923796);
    ai_i8* conv2d_206_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 404224);
    ai_i16* conv2d_206_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(206, 1, {(stai_ptr) conv2d_206_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_206_t_in_0_ptr_const_s8, conv2d_206_t_in_0_shape_w_const_u16, conv2d_206_t_in_0_shape_h_const_u16, conv2d_206_l_stride_1_const_u16, conv2d_206_l_stride_0_const_u16, conv2d_206_t_in_0_shape_ch_const_u16, conv2d_206_t_weight_0_ptr_const_s8, conv2d_206_t_out_0_shape_ch_const_u16, conv2d_206_t_weight_1_ptr_const_s32, conv2d_206_t_in_0_fmt_zero_const_s8, conv2d_206_t_out_0_fmt_zero_const_s8, conv2d_206_t_in_0_fmt_scale_const_f32, conv2d_206_t_out_0_fmt_scale_const_f32, conv2d_206_t_weight_0_fmt_scale_const_f32, conv2d_206_l_out_ch_format_const_layer_format_type, conv2d_206_t_out_0_ptr_s8, 1, 1024, conv2d_206_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(206, 1, {(stai_ptr) conv2d_206_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_206 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_207_pad_before */
  {
      const ai_ptr conv2d_207_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 404224);
    ai_ptr conv2d_207_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 433024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(207, 1, {(stai_ptr) conv2d_207_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_207_pad_before_t_in_0_ptr_const_ptr, conv2d_207_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_207_pad_before_v_pad_constant_value_const_s8), conv2d_207_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_207_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2176), (ai_i32)(2176), (ai_i32)(128), (ai_i32)(128));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(207, 1, {(stai_ptr) conv2d_207_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_207_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_207 */
  {
      const ai_i8* conv2d_207_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 433024);
    const ai_i8* conv2d_207_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 924308);
    const ai_i32* conv2d_207_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 925460);
    ai_i8* conv2d_207_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 380912);
    ai_i16* conv2d_207_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 375424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(207, 1, {(stai_ptr) conv2d_207_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_207_t_in_0_ptr_const_s8, conv2d_207_t_in_0_shape_w_const_u16, conv2d_207_t_in_0_shape_h_const_u16, conv2d_207_t_in_0_shape_ch_const_u16, conv2d_207_t_weight_0_ptr_const_s8, conv2d_207_l_stride_1_const_u16, conv2d_207_l_stride_0_const_u16, conv2d_207_t_weight_1_ptr_const_s32, conv2d_207_t_in_0_fmt_zero_const_s8, conv2d_207_t_out_0_fmt_zero_const_s8, conv2d_207_t_in_0_fmt_scale_const_f32, conv2d_207_t_out_0_fmt_scale_const_f32, conv2d_207_t_weight_0_fmt_scale_const_f32, conv2d_207_t_out_0_ptr_s8, conv2d_207_t_out_0_shape_w_const_u16, conv2d_207_t_out_0_shape_h_const_u16, 0, 5488, conv2d_207_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(207, 1, {(stai_ptr) conv2d_207_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_207 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_208 */
  {
      const ai_i8* conv2d_208_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 380912);
    const ai_i8* conv2d_208_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 925972);
    const ai_i32* conv2d_208_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 942356);
    ai_i8* conv2d_208_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 409712);
    ai_i16* conv2d_208_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(208, 1, {(stai_ptr) conv2d_208_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_208_t_in_0_ptr_const_s8, conv2d_208_t_in_0_shape_w_const_u16, conv2d_208_t_in_0_shape_h_const_u16, conv2d_208_l_stride_1_const_u16, conv2d_208_l_stride_0_const_u16, conv2d_208_t_in_0_shape_ch_const_u16, conv2d_208_t_weight_0_ptr_const_s8, conv2d_208_t_out_0_shape_ch_const_u16, conv2d_208_t_weight_1_ptr_const_s32, conv2d_208_t_in_0_fmt_zero_const_s8, conv2d_208_t_out_0_fmt_zero_const_s8, conv2d_208_t_in_0_fmt_scale_const_f32, conv2d_208_t_out_0_fmt_scale_const_f32, conv2d_208_t_weight_0_fmt_scale_const_f32, conv2d_208_l_out_ch_format_const_layer_format_type, conv2d_208_t_out_0_ptr_s8, 1, 1024, conv2d_208_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(208, 1, {(stai_ptr) conv2d_208_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_208 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_209 */
  {
      const ai_i8* conv2d_209_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 409712);
    const ai_i8* conv2d_209_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 942868);
    const ai_i32* conv2d_209_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 959252);
    ai_i8* conv2d_209_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    ai_i16* conv2d_209_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(209, 1, {(stai_ptr) conv2d_209_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_209_t_in_0_ptr_const_s8, conv2d_209_t_in_0_shape_w_const_u16, conv2d_209_t_in_0_shape_h_const_u16, conv2d_209_l_stride_1_const_u16, conv2d_209_l_stride_0_const_u16, conv2d_209_t_in_0_shape_ch_const_u16, conv2d_209_t_weight_0_ptr_const_s8, conv2d_209_t_out_0_shape_ch_const_u16, conv2d_209_t_weight_1_ptr_const_s32, conv2d_209_t_in_0_fmt_zero_const_s8, conv2d_209_t_out_0_fmt_zero_const_s8, conv2d_209_t_in_0_fmt_scale_const_f32, conv2d_209_t_out_0_fmt_scale_const_f32, conv2d_209_t_weight_0_fmt_scale_const_f32, conv2d_209_l_out_ch_format_const_layer_format_type, conv2d_209_t_out_0_ptr_s8, 1, 1024, conv2d_209_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(209, 1, {(stai_ptr) conv2d_209_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_209 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_210_pad_before */
  {
      const ai_ptr conv2d_210_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 375424);
    ai_ptr conv2d_210_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 404224);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(210, 1, {(stai_ptr) conv2d_210_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_210_pad_before_t_in_0_ptr_const_ptr, conv2d_210_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_210_pad_before_v_pad_constant_value_const_s8), conv2d_210_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_210_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2176), (ai_i32)(2176), (ai_i32)(128), (ai_i32)(128));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(210, 1, {(stai_ptr) conv2d_210_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_210_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_210 */
  {
      const ai_i8* conv2d_210_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 404224);
    const ai_i8* conv2d_210_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 959764);
    const ai_i32* conv2d_210_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 960916);
    ai_i8* conv2d_210_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 441216);
    ai_i16* conv2d_210_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 375424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(210, 1, {(stai_ptr) conv2d_210_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_210_t_in_0_ptr_const_s8, conv2d_210_t_in_0_shape_w_const_u16, conv2d_210_t_in_0_shape_h_const_u16, conv2d_210_t_in_0_shape_ch_const_u16, conv2d_210_t_weight_0_ptr_const_s8, conv2d_210_l_stride_1_const_u16, conv2d_210_l_stride_0_const_u16, conv2d_210_t_weight_1_ptr_const_s32, conv2d_210_t_in_0_fmt_zero_const_s8, conv2d_210_t_out_0_fmt_zero_const_s8, conv2d_210_t_in_0_fmt_scale_const_f32, conv2d_210_t_out_0_fmt_scale_const_f32, conv2d_210_t_weight_0_fmt_scale_const_f32, conv2d_210_t_out_0_ptr_s8, conv2d_210_t_out_0_shape_w_const_u16, conv2d_210_t_out_0_shape_h_const_u16, 0, 5488, conv2d_210_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(210, 1, {(stai_ptr) conv2d_210_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_210 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_211 */
  {
      const ai_i8* conv2d_211_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 441216);
    const ai_i8* conv2d_211_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 961428);
    const ai_i32* conv2d_211_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 977812);
    ai_i8* conv2d_211_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    ai_i16* conv2d_211_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(211, 1, {(stai_ptr) conv2d_211_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_211_t_in_0_ptr_const_s8, conv2d_211_t_in_0_shape_w_const_u16, conv2d_211_t_in_0_shape_h_const_u16, conv2d_211_l_stride_1_const_u16, conv2d_211_l_stride_0_const_u16, conv2d_211_t_in_0_shape_ch_const_u16, conv2d_211_t_weight_0_ptr_const_s8, conv2d_211_t_out_0_shape_ch_const_u16, conv2d_211_t_weight_1_ptr_const_s32, conv2d_211_t_in_0_fmt_zero_const_s8, conv2d_211_t_out_0_fmt_zero_const_s8, conv2d_211_t_in_0_fmt_scale_const_f32, conv2d_211_t_out_0_fmt_scale_const_f32, conv2d_211_t_weight_0_fmt_scale_const_f32, conv2d_211_l_out_ch_format_const_layer_format_type, conv2d_211_t_out_0_ptr_s8, 1, 1024, conv2d_211_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(211, 1, {(stai_ptr) conv2d_211_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_211 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_212 */
  {
      const ai_i8* conv2d_212_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    const ai_i8* conv2d_212_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 978324);
    const ai_i32* conv2d_212_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 994708);
    ai_i8* conv2d_212_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 404224);
    ai_i16* conv2d_212_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(212, 1, {(stai_ptr) conv2d_212_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_212_t_in_0_ptr_const_s8, conv2d_212_t_in_0_shape_w_const_u16, conv2d_212_t_in_0_shape_h_const_u16, conv2d_212_l_stride_1_const_u16, conv2d_212_l_stride_0_const_u16, conv2d_212_t_in_0_shape_ch_const_u16, conv2d_212_t_weight_0_ptr_const_s8, conv2d_212_t_out_0_shape_ch_const_u16, conv2d_212_t_weight_1_ptr_const_s32, conv2d_212_t_in_0_fmt_zero_const_s8, conv2d_212_t_out_0_fmt_zero_const_s8, conv2d_212_t_in_0_fmt_scale_const_f32, conv2d_212_t_out_0_fmt_scale_const_f32, conv2d_212_t_weight_0_fmt_scale_const_f32, conv2d_212_l_out_ch_format_const_layer_format_type, conv2d_212_t_out_0_ptr_s8, 1, 1024, conv2d_212_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(212, 1, {(stai_ptr) conv2d_212_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_212 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_213_pad_before */
  {
      const ai_ptr conv2d_213_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 404224);
    ai_ptr conv2d_213_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 433024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(213, 1, {(stai_ptr) conv2d_213_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_213_pad_before_t_in_0_ptr_const_ptr, conv2d_213_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_213_pad_before_v_pad_constant_value_const_s8), conv2d_213_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_213_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2176), (ai_i32)(2176), (ai_i32)(128), (ai_i32)(128));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(213, 1, {(stai_ptr) conv2d_213_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_213_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_213 */
  {
      const ai_i8* conv2d_213_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 433024);
    const ai_i8* conv2d_213_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 995220);
    const ai_i32* conv2d_213_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 996372);
    ai_i8* conv2d_213_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 380912);
    ai_i16* conv2d_213_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 375424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(213, 1, {(stai_ptr) conv2d_213_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_213_t_in_0_ptr_const_s8, conv2d_213_t_in_0_shape_w_const_u16, conv2d_213_t_in_0_shape_h_const_u16, conv2d_213_t_in_0_shape_ch_const_u16, conv2d_213_t_weight_0_ptr_const_s8, conv2d_213_l_stride_1_const_u16, conv2d_213_l_stride_0_const_u16, conv2d_213_t_weight_1_ptr_const_s32, conv2d_213_t_in_0_fmt_zero_const_s8, conv2d_213_t_out_0_fmt_zero_const_s8, conv2d_213_t_in_0_fmt_scale_const_f32, conv2d_213_t_out_0_fmt_scale_const_f32, conv2d_213_t_weight_0_fmt_scale_const_f32, conv2d_213_t_out_0_ptr_s8, conv2d_213_t_out_0_shape_w_const_u16, conv2d_213_t_out_0_shape_h_const_u16, 0, 5488, conv2d_213_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(213, 1, {(stai_ptr) conv2d_213_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_213 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_214 */
  {
      const ai_i8* conv2d_214_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 380912);
    const ai_i8* conv2d_214_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 996884);
    const ai_i32* conv2d_214_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1013268);
    ai_i8* conv2d_214_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 409712);
    ai_i16* conv2d_214_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(214, 1, {(stai_ptr) conv2d_214_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_214_t_in_0_ptr_const_s8, conv2d_214_t_in_0_shape_w_const_u16, conv2d_214_t_in_0_shape_h_const_u16, conv2d_214_l_stride_1_const_u16, conv2d_214_l_stride_0_const_u16, conv2d_214_t_in_0_shape_ch_const_u16, conv2d_214_t_weight_0_ptr_const_s8, conv2d_214_t_out_0_shape_ch_const_u16, conv2d_214_t_weight_1_ptr_const_s32, conv2d_214_t_in_0_fmt_zero_const_s8, conv2d_214_t_out_0_fmt_zero_const_s8, conv2d_214_t_in_0_fmt_scale_const_f32, conv2d_214_t_out_0_fmt_scale_const_f32, conv2d_214_t_weight_0_fmt_scale_const_f32, conv2d_214_l_out_ch_format_const_layer_format_type, conv2d_214_t_out_0_ptr_s8, 1, 1024, conv2d_214_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(214, 1, {(stai_ptr) conv2d_214_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_214 */
  /* LITE_KERNEL_SECTION BEGIN concat_216 */
  {
    
  forward_lite_concat_concat_216(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_216 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_217 */
  {
      const ai_i8* conv2d_217_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 438512);
    const ai_i8* conv2d_217_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1013780);
    const ai_i32* conv2d_217_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1079316);
    ai_i8* conv2d_217_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    ai_i16* conv2d_217_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(217, 1, {(stai_ptr) conv2d_217_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_217_t_in_0_ptr_const_s8, conv2d_217_t_in_0_shape_w_const_u16, conv2d_217_t_in_0_shape_h_const_u16, conv2d_217_l_stride_1_const_u16, conv2d_217_l_stride_0_const_u16, conv2d_217_t_in_0_shape_ch_const_u16, conv2d_217_t_weight_0_ptr_const_s8, conv2d_217_t_out_0_shape_ch_const_u16, conv2d_217_t_weight_1_ptr_const_s32, conv2d_217_t_in_0_fmt_zero_const_s8, conv2d_217_t_out_0_fmt_zero_const_s8, conv2d_217_t_in_0_fmt_scale_const_f32, conv2d_217_t_out_0_fmt_scale_const_f32, conv2d_217_t_weight_0_fmt_scale_const_f32, conv2d_217_l_out_ch_format_const_layer_format_type, conv2d_217_t_out_0_ptr_s8, 1, 2048, conv2d_217_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(217, 1, {(stai_ptr) conv2d_217_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_217 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_218 */
  {
      const ai_i8* conv2d_218_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    const ai_i8* conv2d_218_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1080340);
    const ai_i32* conv2d_218_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1096724);
    ai_i8* conv2d_218_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 512);
    ai_i16* conv2d_218_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(218, 1, {(stai_ptr) conv2d_218_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_218_t_in_0_ptr_const_s8, conv2d_218_t_in_0_shape_w_const_u16, conv2d_218_t_in_0_shape_h_const_u16, conv2d_218_l_stride_1_const_u16, conv2d_218_l_stride_0_const_u16, conv2d_218_t_in_0_shape_ch_const_u16, conv2d_218_t_weight_0_ptr_const_s8, conv2d_218_t_out_0_shape_ch_const_u16, conv2d_218_t_weight_1_ptr_const_s32, conv2d_218_t_in_0_fmt_zero_const_s8, conv2d_218_t_out_0_fmt_zero_const_s8, conv2d_218_t_in_0_fmt_scale_const_f32, conv2d_218_t_out_0_fmt_scale_const_f32, conv2d_218_t_weight_0_fmt_scale_const_f32, conv2d_218_l_out_ch_format_const_layer_format_type, conv2d_218_t_out_0_ptr_s8, 1, 512, conv2d_218_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(218, 1, {(stai_ptr) conv2d_218_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_218 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_219_pad_before */
  {
      const ai_ptr conv2d_219_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 512);
    ai_ptr conv2d_219_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 375424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(219, 1, {(stai_ptr) conv2d_219_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_219_pad_before_t_in_0_ptr_const_ptr, conv2d_219_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_219_pad_before_v_pad_constant_value_const_s8), conv2d_219_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_219_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(960), (ai_i32)(1088), (ai_i32)(1088), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(219, 1, {(stai_ptr) conv2d_219_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_219_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_219 */
  {
      const ai_i8* conv2d_219_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    const ai_i8* conv2d_219_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1096980);
    const ai_i32* conv2d_219_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1097556);
    ai_i8* conv2d_219_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 393920);
    ai_i16* conv2d_219_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 14912);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(219, 1, {(stai_ptr) conv2d_219_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_219_t_in_0_ptr_const_s8, conv2d_219_t_in_0_shape_w_const_u16, conv2d_219_t_in_0_shape_h_const_u16, conv2d_219_t_in_0_shape_ch_const_u16, conv2d_219_t_weight_0_ptr_const_s8, conv2d_219_l_stride_1_const_u16, conv2d_219_l_stride_0_const_u16, conv2d_219_t_weight_1_ptr_const_s32, conv2d_219_t_in_0_fmt_zero_const_s8, conv2d_219_t_out_0_fmt_zero_const_s8, conv2d_219_t_in_0_fmt_scale_const_f32, conv2d_219_t_out_0_fmt_scale_const_f32, conv2d_219_t_weight_0_fmt_scale_const_f32, conv2d_219_t_out_0_ptr_s8, conv2d_219_t_out_0_shape_w_const_u16, conv2d_219_t_out_0_shape_h_const_u16, 0, 4976, conv2d_219_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(219, 1, {(stai_ptr) conv2d_219_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_219 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_220 */
  {
      const ai_i8* conv2d_220_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 393920);
    const ai_i8* conv2d_220_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1097812);
    const ai_i32* conv2d_220_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1101908);
    ai_i8* conv2d_220_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 14912);
    ai_i16* conv2d_220_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(220, 1, {(stai_ptr) conv2d_220_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_220_t_in_0_ptr_const_s8, conv2d_220_t_in_0_shape_w_const_u16, conv2d_220_t_in_0_shape_h_const_u16, conv2d_220_l_stride_1_const_u16, conv2d_220_l_stride_0_const_u16, conv2d_220_t_in_0_shape_ch_const_u16, conv2d_220_t_weight_0_ptr_const_s8, conv2d_220_t_out_0_shape_ch_const_u16, conv2d_220_t_weight_1_ptr_const_s32, conv2d_220_t_in_0_fmt_zero_const_s8, conv2d_220_t_out_0_fmt_zero_const_s8, conv2d_220_t_in_0_fmt_scale_const_f32, conv2d_220_t_out_0_fmt_scale_const_f32, conv2d_220_t_weight_0_fmt_scale_const_f32, conv2d_220_l_out_ch_format_const_layer_format_type, conv2d_220_t_out_0_ptr_s8, 1, 512, conv2d_220_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(220, 1, {(stai_ptr) conv2d_220_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_220 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_221_pad_before */
  {
      const ai_ptr conv2d_221_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 14912);
    ai_ptr conv2d_221_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 375424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(221, 1, {(stai_ptr) conv2d_221_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_221_pad_before_t_in_0_ptr_const_ptr, conv2d_221_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_221_pad_before_v_pad_constant_value_const_s8), conv2d_221_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_221_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(960), (ai_i32)(1088), (ai_i32)(1088), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(221, 1, {(stai_ptr) conv2d_221_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_221_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_221 */
  {
      const ai_i8* conv2d_221_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    const ai_i8* conv2d_221_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1102164);
    const ai_i32* conv2d_221_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1102740);
    ai_i8* conv2d_221_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 393920);
    ai_i16* conv2d_221_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 14912);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(221, 1, {(stai_ptr) conv2d_221_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_221_t_in_0_ptr_const_s8, conv2d_221_t_in_0_shape_w_const_u16, conv2d_221_t_in_0_shape_h_const_u16, conv2d_221_t_in_0_shape_ch_const_u16, conv2d_221_t_weight_0_ptr_const_s8, conv2d_221_l_stride_1_const_u16, conv2d_221_l_stride_0_const_u16, conv2d_221_t_weight_1_ptr_const_s32, conv2d_221_t_in_0_fmt_zero_const_s8, conv2d_221_t_out_0_fmt_zero_const_s8, conv2d_221_t_in_0_fmt_scale_const_f32, conv2d_221_t_out_0_fmt_scale_const_f32, conv2d_221_t_weight_0_fmt_scale_const_f32, conv2d_221_t_out_0_ptr_s8, conv2d_221_t_out_0_shape_w_const_u16, conv2d_221_t_out_0_shape_h_const_u16, 0, 4976, conv2d_221_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(221, 1, {(stai_ptr) conv2d_221_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_221 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_222 */
  {
      const ai_i8* conv2d_222_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 393920);
    const ai_i8* conv2d_222_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1102996);
    const ai_i32* conv2d_222_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1107092);
    ai_i8* conv2d_222_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 14912);
    ai_i16* conv2d_222_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(222, 1, {(stai_ptr) conv2d_222_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_222_t_in_0_ptr_const_s8, conv2d_222_t_in_0_shape_w_const_u16, conv2d_222_t_in_0_shape_h_const_u16, conv2d_222_l_stride_1_const_u16, conv2d_222_l_stride_0_const_u16, conv2d_222_t_in_0_shape_ch_const_u16, conv2d_222_t_weight_0_ptr_const_s8, conv2d_222_t_out_0_shape_ch_const_u16, conv2d_222_t_weight_1_ptr_const_s32, conv2d_222_t_in_0_fmt_zero_const_s8, conv2d_222_t_out_0_fmt_zero_const_s8, conv2d_222_t_in_0_fmt_scale_const_f32, conv2d_222_t_out_0_fmt_scale_const_f32, conv2d_222_t_weight_0_fmt_scale_const_f32, conv2d_222_l_out_ch_format_const_layer_format_type, conv2d_222_t_out_0_ptr_s8, 1, 512, conv2d_222_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(222, 1, {(stai_ptr) conv2d_222_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_222 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_223 */
  {
      const ai_i8* conv2d_223_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 14912);
    const ai_i8* conv2d_223_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1107348);
    const ai_i32* conv2d_223_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1107540);
    ai_i8* conv2d_223_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    ai_i16* conv2d_223_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(223, 1, {(stai_ptr) conv2d_223_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_223_t_in_0_ptr_const_s8, conv2d_223_t_in_0_shape_w_const_u16, conv2d_223_t_in_0_shape_h_const_u16, conv2d_223_l_stride_1_const_u16, conv2d_223_l_stride_0_const_u16, conv2d_223_t_in_0_shape_ch_const_u16, conv2d_223_t_weight_0_ptr_const_s8, conv2d_223_t_out_0_shape_ch_const_u16, conv2d_223_t_weight_1_ptr_const_s32, conv2d_223_t_in_0_fmt_zero_const_s8, conv2d_223_t_out_0_fmt_zero_const_s8, conv2d_223_t_in_0_fmt_scale_const_f32, conv2d_223_t_out_0_fmt_scale_const_f32, conv2d_223_t_weight_0_fmt_scale_const_f32, conv2d_223_l_out_ch_format_const_layer_format_type, conv2d_223_t_out_0_ptr_s8, 1, 24, conv2d_223_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(223, 1, {(stai_ptr) conv2d_223_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_223 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_224_pad_before */
  {
      const ai_ptr conv2d_224_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 512);
    ai_ptr conv2d_224_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 376100);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(224, 1, {(stai_ptr) conv2d_224_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_224_pad_before_t_in_0_ptr_const_ptr, conv2d_224_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_224_pad_before_v_pad_constant_value_const_s8), conv2d_224_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_224_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(960), (ai_i32)(1088), (ai_i32)(1088), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(224, 1, {(stai_ptr) conv2d_224_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_224_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_224 */
  {
      const ai_i8* conv2d_224_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 376100);
    const ai_i8* conv2d_224_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1107552);
    const ai_i32* conv2d_224_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1108128);
    ai_i8* conv2d_224_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 4976);
    ai_i16* conv2d_224_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(224, 1, {(stai_ptr) conv2d_224_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_224_t_in_0_ptr_const_s8, conv2d_224_t_in_0_shape_w_const_u16, conv2d_224_t_in_0_shape_h_const_u16, conv2d_224_t_in_0_shape_ch_const_u16, conv2d_224_t_weight_0_ptr_const_s8, conv2d_224_l_stride_1_const_u16, conv2d_224_l_stride_0_const_u16, conv2d_224_t_weight_1_ptr_const_s32, conv2d_224_t_in_0_fmt_zero_const_s8, conv2d_224_t_out_0_fmt_zero_const_s8, conv2d_224_t_in_0_fmt_scale_const_f32, conv2d_224_t_out_0_fmt_scale_const_f32, conv2d_224_t_weight_0_fmt_scale_const_f32, conv2d_224_t_out_0_ptr_s8, conv2d_224_t_out_0_shape_w_const_u16, conv2d_224_t_out_0_shape_h_const_u16, 0, 4976, conv2d_224_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(224, 1, {(stai_ptr) conv2d_224_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_224 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_225 */
  {
      const ai_i8* conv2d_225_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 4976);
    const ai_i8* conv2d_225_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1108384);
    const ai_i32* conv2d_225_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1112480);
    ai_i8* conv2d_225_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 376100);
    ai_i16* conv2d_225_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(225, 1, {(stai_ptr) conv2d_225_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_225_t_in_0_ptr_const_s8, conv2d_225_t_in_0_shape_w_const_u16, conv2d_225_t_in_0_shape_h_const_u16, conv2d_225_l_stride_1_const_u16, conv2d_225_l_stride_0_const_u16, conv2d_225_t_in_0_shape_ch_const_u16, conv2d_225_t_weight_0_ptr_const_s8, conv2d_225_t_out_0_shape_ch_const_u16, conv2d_225_t_weight_1_ptr_const_s32, conv2d_225_t_in_0_fmt_zero_const_s8, conv2d_225_t_out_0_fmt_zero_const_s8, conv2d_225_t_in_0_fmt_scale_const_f32, conv2d_225_t_out_0_fmt_scale_const_f32, conv2d_225_t_weight_0_fmt_scale_const_f32, conv2d_225_l_out_ch_format_const_layer_format_type, conv2d_225_t_out_0_ptr_s8, 1, 512, conv2d_225_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(225, 1, {(stai_ptr) conv2d_225_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_225 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_226_pad_before */
  {
      const ai_ptr conv2d_226_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 376100);
    ai_ptr conv2d_226_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(226, 1, {(stai_ptr) conv2d_226_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_226_pad_before_t_in_0_ptr_const_ptr, conv2d_226_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_226_pad_before_v_pad_constant_value_const_s8), conv2d_226_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_226_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(960), (ai_i32)(1088), (ai_i32)(1088), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(226, 1, {(stai_ptr) conv2d_226_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_226_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_226 */
  {
      const ai_i8* conv2d_226_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    const ai_i8* conv2d_226_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1112736);
    const ai_i32* conv2d_226_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1113312);
    ai_i8* conv2d_226_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 376100);
    ai_i16* conv2d_226_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 18496);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(226, 1, {(stai_ptr) conv2d_226_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_226_t_in_0_ptr_const_s8, conv2d_226_t_in_0_shape_w_const_u16, conv2d_226_t_in_0_shape_h_const_u16, conv2d_226_t_in_0_shape_ch_const_u16, conv2d_226_t_weight_0_ptr_const_s8, conv2d_226_l_stride_1_const_u16, conv2d_226_l_stride_0_const_u16, conv2d_226_t_weight_1_ptr_const_s32, conv2d_226_t_in_0_fmt_zero_const_s8, conv2d_226_t_out_0_fmt_zero_const_s8, conv2d_226_t_in_0_fmt_scale_const_f32, conv2d_226_t_out_0_fmt_scale_const_f32, conv2d_226_t_weight_0_fmt_scale_const_f32, conv2d_226_t_out_0_ptr_s8, conv2d_226_t_out_0_shape_w_const_u16, conv2d_226_t_out_0_shape_h_const_u16, 0, 4976, conv2d_226_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(226, 1, {(stai_ptr) conv2d_226_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_226 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_227 */
  {
      const ai_i8* conv2d_227_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 376100);
    const ai_i8* conv2d_227_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1113568);
    const ai_i32* conv2d_227_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1117664);
    ai_i8* conv2d_227_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 512);
    ai_i16* conv2d_227_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(227, 1, {(stai_ptr) conv2d_227_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_227_t_in_0_ptr_const_s8, conv2d_227_t_in_0_shape_w_const_u16, conv2d_227_t_in_0_shape_h_const_u16, conv2d_227_l_stride_1_const_u16, conv2d_227_l_stride_0_const_u16, conv2d_227_t_in_0_shape_ch_const_u16, conv2d_227_t_weight_0_ptr_const_s8, conv2d_227_t_out_0_shape_ch_const_u16, conv2d_227_t_weight_1_ptr_const_s32, conv2d_227_t_in_0_fmt_zero_const_s8, conv2d_227_t_out_0_fmt_zero_const_s8, conv2d_227_t_in_0_fmt_scale_const_f32, conv2d_227_t_out_0_fmt_scale_const_f32, conv2d_227_t_weight_0_fmt_scale_const_f32, conv2d_227_l_out_ch_format_const_layer_format_type, conv2d_227_t_out_0_ptr_s8, 1, 512, conv2d_227_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(227, 1, {(stai_ptr) conv2d_227_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_227 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_229 */
  {
      const ai_i8* conv2d_229_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 512);
    const ai_i8* conv2d_229_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1117920);
    const ai_i32* conv2d_229_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1118688);
    ai_i8* conv2d_229_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 14912);
    ai_i16* conv2d_229_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(229, 1, {(stai_ptr) conv2d_229_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_229_t_in_0_ptr_const_s8, conv2d_229_t_in_0_shape_w_const_u16, conv2d_229_t_in_0_shape_h_const_u16, conv2d_229_l_stride_1_const_u16, conv2d_229_l_stride_0_const_u16, conv2d_229_t_in_0_shape_ch_const_u16, conv2d_229_t_weight_0_ptr_const_s8, conv2d_229_t_out_0_shape_ch_const_u16, conv2d_229_t_weight_1_ptr_const_s32, conv2d_229_t_in_0_fmt_zero_const_s8, conv2d_229_t_out_0_fmt_zero_const_s8, conv2d_229_t_in_0_fmt_scale_const_f32, conv2d_229_t_out_0_fmt_scale_const_f32, conv2d_229_t_weight_0_fmt_scale_const_f32, conv2d_229_l_out_ch_format_const_layer_format_type, conv2d_229_t_out_0_ptr_s8, 1, 96, conv2d_229_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(229, 1, {(stai_ptr) conv2d_229_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_229 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_228 */
  {
      const ai_i8* conv2d_228_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 512);
    const ai_i8* conv2d_228_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1118736);
    const ai_i32* conv2d_228_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1118928);
    ai_i8* conv2d_228_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 17612);
    ai_i16* conv2d_228_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(228, 1, {(stai_ptr) conv2d_228_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_228_t_in_0_ptr_const_s8, conv2d_228_t_in_0_shape_w_const_u16, conv2d_228_t_in_0_shape_h_const_u16, conv2d_228_l_stride_1_const_u16, conv2d_228_l_stride_0_const_u16, conv2d_228_t_in_0_shape_ch_const_u16, conv2d_228_t_weight_0_ptr_const_s8, conv2d_228_t_out_0_shape_ch_const_u16, conv2d_228_t_weight_1_ptr_const_s32, conv2d_228_t_in_0_fmt_zero_const_s8, conv2d_228_t_out_0_fmt_zero_const_s8, conv2d_228_t_in_0_fmt_scale_const_f32, conv2d_228_t_out_0_fmt_scale_const_f32, conv2d_228_t_weight_0_fmt_scale_const_f32, conv2d_228_l_out_ch_format_const_layer_format_type, conv2d_228_t_out_0_ptr_s8, 1, 24, conv2d_228_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(228, 1, {(stai_ptr) conv2d_228_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_228 */
  /* LITE_KERNEL_SECTION BEGIN concat_230 */
  {
    
  forward_lite_concat_concat_230(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_230 */
  /* LITE_KERNEL_SECTION BEGIN conversion_231 */
  {
      const ai_i8* conversion_231_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 0);
    ai_float* conversion_231_t_out_0_ptr_f32 = (ai_float*)(net_ctx->_outputs[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(231, 1, {(stai_ptr) conversion_231_t_in_0_ptr_const_s8});
    
  forward_lite_node_convert_integer_is8of32(conversion_231_t_in_0_ptr_const_s8, conversion_231_t_out_0_ptr_f32, conversion_231_t_out_0_shape_h_w_ch_d_prod_const_u32, conversion_231_t_in_0_fmt_scale_const_f32, conversion_231_t_in_0_fmt_zero_const_s8);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(231, 1, {(stai_ptr) conversion_231_t_out_0_ptr_f32});
  }
  /* LITE_KERNEL_SECTION END conversion_231 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_188 */
  {
      const ai_i8* conv2d_188_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    const ai_i8* conv2d_188_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1118940);
    const ai_i32* conv2d_188_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1127132);
    ai_i8* conv2d_188_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 375424);
    ai_i16* conv2d_188_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(188, 1, {(stai_ptr) conv2d_188_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_188_t_in_0_ptr_const_s8, conv2d_188_t_in_0_shape_w_const_u16, conv2d_188_t_in_0_shape_h_const_u16, conv2d_188_l_stride_1_const_u16, conv2d_188_l_stride_0_const_u16, conv2d_188_t_in_0_shape_ch_const_u16, conv2d_188_t_weight_0_ptr_const_s8, conv2d_188_t_out_0_shape_ch_const_u16, conv2d_188_t_weight_1_ptr_const_s32, conv2d_188_t_in_0_fmt_zero_const_s8, conv2d_188_t_out_0_fmt_zero_const_s8, conv2d_188_t_in_0_fmt_scale_const_f32, conv2d_188_t_out_0_fmt_scale_const_f32, conv2d_188_t_weight_0_fmt_scale_const_f32, conv2d_188_l_out_ch_format_const_layer_format_type, conv2d_188_t_out_0_ptr_s8, 1, 512, conv2d_188_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(188, 1, {(stai_ptr) conv2d_188_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_188 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_189_pad_before */
  {
      const ai_ptr conv2d_189_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 375424);
    ai_ptr conv2d_189_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 260224);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(189, 1, {(stai_ptr) conv2d_189_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_189_pad_before_t_in_0_ptr_const_ptr, conv2d_189_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_189_pad_before_v_pad_constant_value_const_s8), conv2d_189_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_189_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(189, 1, {(stai_ptr) conv2d_189_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_189_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_189 */
  {
      const ai_i8* conv2d_189_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    const ai_i8* conv2d_189_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1127388);
    const ai_i32* conv2d_189_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1127964);
    ai_i8* conv2d_189_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 433024);
    ai_i16* conv2d_189_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 20252);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(189, 1, {(stai_ptr) conv2d_189_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_189_t_in_0_ptr_const_s8, conv2d_189_t_in_0_shape_w_const_u16, conv2d_189_t_in_0_shape_h_const_u16, conv2d_189_t_in_0_shape_ch_const_u16, conv2d_189_t_weight_0_ptr_const_s8, conv2d_189_l_stride_1_const_u16, conv2d_189_l_stride_0_const_u16, conv2d_189_t_weight_1_ptr_const_s32, conv2d_189_t_in_0_fmt_zero_const_s8, conv2d_189_t_out_0_fmt_zero_const_s8, conv2d_189_t_in_0_fmt_scale_const_f32, conv2d_189_t_out_0_fmt_scale_const_f32, conv2d_189_t_weight_0_fmt_scale_const_f32, conv2d_189_t_out_0_ptr_s8, conv2d_189_t_out_0_shape_w_const_u16, conv2d_189_t_out_0_shape_h_const_u16, 0, 4976, conv2d_189_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(189, 1, {(stai_ptr) conv2d_189_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_189 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_190 */
  {
      const ai_i8* conv2d_190_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 433024);
    const ai_i8* conv2d_190_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1128220);
    const ai_i32* conv2d_190_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1132316);
    ai_i8* conv2d_190_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    ai_i16* conv2d_190_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(190, 1, {(stai_ptr) conv2d_190_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_190_t_in_0_ptr_const_s8, conv2d_190_t_in_0_shape_w_const_u16, conv2d_190_t_in_0_shape_h_const_u16, conv2d_190_l_stride_1_const_u16, conv2d_190_l_stride_0_const_u16, conv2d_190_t_in_0_shape_ch_const_u16, conv2d_190_t_weight_0_ptr_const_s8, conv2d_190_t_out_0_shape_ch_const_u16, conv2d_190_t_weight_1_ptr_const_s32, conv2d_190_t_in_0_fmt_zero_const_s8, conv2d_190_t_out_0_fmt_zero_const_s8, conv2d_190_t_in_0_fmt_scale_const_f32, conv2d_190_t_out_0_fmt_scale_const_f32, conv2d_190_t_weight_0_fmt_scale_const_f32, conv2d_190_l_out_ch_format_const_layer_format_type, conv2d_190_t_out_0_ptr_s8, 1, 512, conv2d_190_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(190, 1, {(stai_ptr) conv2d_190_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_190 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_191_pad_before */
  {
      const ai_ptr conv2d_191_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 260224);
    ai_ptr conv2d_191_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 433024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(191, 1, {(stai_ptr) conv2d_191_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_191_pad_before_t_in_0_ptr_const_ptr, conv2d_191_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_191_pad_before_v_pad_constant_value_const_s8), conv2d_191_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_191_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(191, 1, {(stai_ptr) conv2d_191_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_191_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_191 */
  {
      const ai_i8* conv2d_191_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 433024);
    const ai_i8* conv2d_191_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1132572);
    const ai_i32* conv2d_191_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1133148);
    ai_i8* conv2d_191_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    ai_i16* conv2d_191_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 20252);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(191, 1, {(stai_ptr) conv2d_191_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_191_t_in_0_ptr_const_s8, conv2d_191_t_in_0_shape_w_const_u16, conv2d_191_t_in_0_shape_h_const_u16, conv2d_191_t_in_0_shape_ch_const_u16, conv2d_191_t_weight_0_ptr_const_s8, conv2d_191_l_stride_1_const_u16, conv2d_191_l_stride_0_const_u16, conv2d_191_t_weight_1_ptr_const_s32, conv2d_191_t_in_0_fmt_zero_const_s8, conv2d_191_t_out_0_fmt_zero_const_s8, conv2d_191_t_in_0_fmt_scale_const_f32, conv2d_191_t_out_0_fmt_scale_const_f32, conv2d_191_t_weight_0_fmt_scale_const_f32, conv2d_191_t_out_0_ptr_s8, conv2d_191_t_out_0_shape_w_const_u16, conv2d_191_t_out_0_shape_h_const_u16, 0, 4976, conv2d_191_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(191, 1, {(stai_ptr) conv2d_191_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_191 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_192 */
  {
      const ai_i8* conv2d_192_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    const ai_i8* conv2d_192_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1133404);
    const ai_i32* conv2d_192_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1137500);
    ai_i8* conv2d_192_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    ai_i16* conv2d_192_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(192, 1, {(stai_ptr) conv2d_192_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_192_t_in_0_ptr_const_s8, conv2d_192_t_in_0_shape_w_const_u16, conv2d_192_t_in_0_shape_h_const_u16, conv2d_192_l_stride_1_const_u16, conv2d_192_l_stride_0_const_u16, conv2d_192_t_in_0_shape_ch_const_u16, conv2d_192_t_weight_0_ptr_const_s8, conv2d_192_t_out_0_shape_ch_const_u16, conv2d_192_t_weight_1_ptr_const_s32, conv2d_192_t_in_0_fmt_zero_const_s8, conv2d_192_t_out_0_fmt_zero_const_s8, conv2d_192_t_in_0_fmt_scale_const_f32, conv2d_192_t_out_0_fmt_scale_const_f32, conv2d_192_t_weight_0_fmt_scale_const_f32, conv2d_192_l_out_ch_format_const_layer_format_type, conv2d_192_t_out_0_ptr_s8, 1, 512, conv2d_192_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(192, 1, {(stai_ptr) conv2d_192_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_192 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_193 */
  {
      const ai_i8* conv2d_193_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    const ai_i8* conv2d_193_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1137756);
    const ai_i32* conv2d_193_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1137948);
    ai_i8* conv2d_193_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 24);
    ai_i16* conv2d_193_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(193, 1, {(stai_ptr) conv2d_193_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_193_t_in_0_ptr_const_s8, conv2d_193_t_in_0_shape_w_const_u16, conv2d_193_t_in_0_shape_h_const_u16, conv2d_193_l_stride_1_const_u16, conv2d_193_l_stride_0_const_u16, conv2d_193_t_in_0_shape_ch_const_u16, conv2d_193_t_weight_0_ptr_const_s8, conv2d_193_t_out_0_shape_ch_const_u16, conv2d_193_t_weight_1_ptr_const_s32, conv2d_193_t_in_0_fmt_zero_const_s8, conv2d_193_t_out_0_fmt_zero_const_s8, conv2d_193_t_in_0_fmt_scale_const_f32, conv2d_193_t_out_0_fmt_scale_const_f32, conv2d_193_t_weight_0_fmt_scale_const_f32, conv2d_193_l_out_ch_format_const_layer_format_type, conv2d_193_t_out_0_ptr_s8, 1, 24, conv2d_193_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(193, 1, {(stai_ptr) conv2d_193_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_193 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_194_pad_before */
  {
      const ai_ptr conv2d_194_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 375424);
    ai_ptr conv2d_194_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 260224);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(194, 1, {(stai_ptr) conv2d_194_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_194_pad_before_t_in_0_ptr_const_ptr, conv2d_194_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_194_pad_before_v_pad_constant_value_const_s8), conv2d_194_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_194_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(194, 1, {(stai_ptr) conv2d_194_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_194_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_194 */
  {
      const ai_i8* conv2d_194_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    const ai_i8* conv2d_194_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1137960);
    const ai_i32* conv2d_194_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1138536);
    ai_i8* conv2d_194_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 325760);
    ai_i16* conv2d_194_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 20252);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(194, 1, {(stai_ptr) conv2d_194_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_194_t_in_0_ptr_const_s8, conv2d_194_t_in_0_shape_w_const_u16, conv2d_194_t_in_0_shape_h_const_u16, conv2d_194_t_in_0_shape_ch_const_u16, conv2d_194_t_weight_0_ptr_const_s8, conv2d_194_l_stride_1_const_u16, conv2d_194_l_stride_0_const_u16, conv2d_194_t_weight_1_ptr_const_s32, conv2d_194_t_in_0_fmt_zero_const_s8, conv2d_194_t_out_0_fmt_zero_const_s8, conv2d_194_t_in_0_fmt_scale_const_f32, conv2d_194_t_out_0_fmt_scale_const_f32, conv2d_194_t_weight_0_fmt_scale_const_f32, conv2d_194_t_out_0_ptr_s8, conv2d_194_t_out_0_shape_w_const_u16, conv2d_194_t_out_0_shape_h_const_u16, 0, 4976, conv2d_194_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(194, 1, {(stai_ptr) conv2d_194_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_194 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_195 */
  {
      const ai_i8* conv2d_195_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 325760);
    const ai_i8* conv2d_195_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1138792);
    const ai_i32* conv2d_195_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1142888);
    ai_i8* conv2d_195_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    ai_i16* conv2d_195_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 2724);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(195, 1, {(stai_ptr) conv2d_195_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_195_t_in_0_ptr_const_s8, conv2d_195_t_in_0_shape_w_const_u16, conv2d_195_t_in_0_shape_h_const_u16, conv2d_195_l_stride_1_const_u16, conv2d_195_l_stride_0_const_u16, conv2d_195_t_in_0_shape_ch_const_u16, conv2d_195_t_weight_0_ptr_const_s8, conv2d_195_t_out_0_shape_ch_const_u16, conv2d_195_t_weight_1_ptr_const_s32, conv2d_195_t_in_0_fmt_zero_const_s8, conv2d_195_t_out_0_fmt_zero_const_s8, conv2d_195_t_in_0_fmt_scale_const_f32, conv2d_195_t_out_0_fmt_scale_const_f32, conv2d_195_t_weight_0_fmt_scale_const_f32, conv2d_195_l_out_ch_format_const_layer_format_type, conv2d_195_t_out_0_ptr_s8, 1, 512, conv2d_195_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(195, 1, {(stai_ptr) conv2d_195_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_195 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_196_pad_before */
  {
      const ai_ptr conv2d_196_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 260224);
    ai_ptr conv2d_196_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 317824);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(196, 1, {(stai_ptr) conv2d_196_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_196_pad_before_t_in_0_ptr_const_ptr, conv2d_196_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_196_pad_before_v_pad_constant_value_const_s8), conv2d_196_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_196_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1920), (ai_i32)(2048), (ai_i32)(2048), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(196, 1, {(stai_ptr) conv2d_196_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_196_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_196 */
  {
      const ai_i8* conv2d_196_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    const ai_i8* conv2d_196_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1143144);
    const ai_i32* conv2d_196_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1143720);
    ai_i8* conv2d_196_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    ai_i16* conv2d_196_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 20252);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(196, 1, {(stai_ptr) conv2d_196_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_196_t_in_0_ptr_const_s8, conv2d_196_t_in_0_shape_w_const_u16, conv2d_196_t_in_0_shape_h_const_u16, conv2d_196_t_in_0_shape_ch_const_u16, conv2d_196_t_weight_0_ptr_const_s8, conv2d_196_l_stride_1_const_u16, conv2d_196_l_stride_0_const_u16, conv2d_196_t_weight_1_ptr_const_s32, conv2d_196_t_in_0_fmt_zero_const_s8, conv2d_196_t_out_0_fmt_zero_const_s8, conv2d_196_t_in_0_fmt_scale_const_f32, conv2d_196_t_out_0_fmt_scale_const_f32, conv2d_196_t_weight_0_fmt_scale_const_f32, conv2d_196_t_out_0_ptr_s8, conv2d_196_t_out_0_shape_w_const_u16, conv2d_196_t_out_0_shape_h_const_u16, 0, 4976, conv2d_196_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(196, 1, {(stai_ptr) conv2d_196_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_196 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_197 */
  {
      const ai_i8* conv2d_197_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    const ai_i8* conv2d_197_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1143976);
    const ai_i32* conv2d_197_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1148072);
    ai_i8* conv2d_197_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    ai_i16* conv2d_197_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 2724);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(197, 1, {(stai_ptr) conv2d_197_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_197_t_in_0_ptr_const_s8, conv2d_197_t_in_0_shape_w_const_u16, conv2d_197_t_in_0_shape_h_const_u16, conv2d_197_l_stride_1_const_u16, conv2d_197_l_stride_0_const_u16, conv2d_197_t_in_0_shape_ch_const_u16, conv2d_197_t_weight_0_ptr_const_s8, conv2d_197_t_out_0_shape_ch_const_u16, conv2d_197_t_weight_1_ptr_const_s32, conv2d_197_t_in_0_fmt_zero_const_s8, conv2d_197_t_out_0_fmt_zero_const_s8, conv2d_197_t_in_0_fmt_scale_const_f32, conv2d_197_t_out_0_fmt_scale_const_f32, conv2d_197_t_weight_0_fmt_scale_const_f32, conv2d_197_l_out_ch_format_const_layer_format_type, conv2d_197_t_out_0_ptr_s8, 1, 512, conv2d_197_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(197, 1, {(stai_ptr) conv2d_197_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_197 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_199 */
  {
      const ai_i8* conv2d_199_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    const ai_i8* conv2d_199_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1148328);
    const ai_i32* conv2d_199_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1149096);
    ai_i8* conv2d_199_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 260224);
    ai_i16* conv2d_199_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 2724);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(199, 1, {(stai_ptr) conv2d_199_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_199_t_in_0_ptr_const_s8, conv2d_199_t_in_0_shape_w_const_u16, conv2d_199_t_in_0_shape_h_const_u16, conv2d_199_l_stride_1_const_u16, conv2d_199_l_stride_0_const_u16, conv2d_199_t_in_0_shape_ch_const_u16, conv2d_199_t_weight_0_ptr_const_s8, conv2d_199_t_out_0_shape_ch_const_u16, conv2d_199_t_weight_1_ptr_const_s32, conv2d_199_t_in_0_fmt_zero_const_s8, conv2d_199_t_out_0_fmt_zero_const_s8, conv2d_199_t_in_0_fmt_scale_const_f32, conv2d_199_t_out_0_fmt_scale_const_f32, conv2d_199_t_weight_0_fmt_scale_const_f32, conv2d_199_l_out_ch_format_const_layer_format_type, conv2d_199_t_out_0_ptr_s8, 1, 96, conv2d_199_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(199, 1, {(stai_ptr) conv2d_199_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_199 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_198 */
  {
      const ai_i8* conv2d_198_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 317824);
    const ai_i8* conv2d_198_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1149144);
    const ai_i32* conv2d_198_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1149336);
    ai_i8* conv2d_198_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 20252);
    ai_i16* conv2d_198_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(198, 1, {(stai_ptr) conv2d_198_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_198_t_in_0_ptr_const_s8, conv2d_198_t_in_0_shape_w_const_u16, conv2d_198_t_in_0_shape_h_const_u16, conv2d_198_l_stride_1_const_u16, conv2d_198_l_stride_0_const_u16, conv2d_198_t_in_0_shape_ch_const_u16, conv2d_198_t_weight_0_ptr_const_s8, conv2d_198_t_out_0_shape_ch_const_u16, conv2d_198_t_weight_1_ptr_const_s32, conv2d_198_t_in_0_fmt_zero_const_s8, conv2d_198_t_out_0_fmt_zero_const_s8, conv2d_198_t_in_0_fmt_scale_const_f32, conv2d_198_t_out_0_fmt_scale_const_f32, conv2d_198_t_weight_0_fmt_scale_const_f32, conv2d_198_l_out_ch_format_const_layer_format_type, conv2d_198_t_out_0_ptr_s8, 1, 24, conv2d_198_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(198, 1, {(stai_ptr) conv2d_198_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_198 */
  /* LITE_KERNEL_SECTION BEGIN concat_200 */
  {
    
  forward_lite_concat_concat_200(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_200 */
  /* LITE_KERNEL_SECTION BEGIN conversion_201 */
  {
      const ai_i8* conversion_201_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 271024);
    ai_float* conversion_201_t_out_0_ptr_f32 = (ai_float*)(net_ctx->_outputs[2] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(201, 1, {(stai_ptr) conversion_201_t_in_0_ptr_const_s8});
    
  forward_lite_node_convert_integer_is8of32(conversion_201_t_in_0_ptr_const_s8, conversion_201_t_out_0_ptr_f32, conversion_201_t_out_0_shape_h_w_ch_d_prod_const_u32, conversion_201_t_in_0_fmt_scale_const_f32, conversion_201_t_in_0_fmt_zero_const_s8);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(201, 1, {(stai_ptr) conversion_201_t_out_0_ptr_f32});
  }
  /* LITE_KERNEL_SECTION END conversion_201 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_158 */
  {
      const ai_i8* conv2d_158_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 29824);
    const ai_i8* conv2d_158_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1149348);
    const ai_i32* conv2d_158_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1153444);
    ai_i8* conv2d_158_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 352024);
    ai_i16* conv2d_158_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(158, 1, {(stai_ptr) conv2d_158_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_158_t_in_0_ptr_const_s8, conv2d_158_t_in_0_shape_w_const_u16, conv2d_158_t_in_0_shape_h_const_u16, conv2d_158_l_stride_1_const_u16, conv2d_158_l_stride_0_const_u16, conv2d_158_t_in_0_shape_ch_const_u16, conv2d_158_t_weight_0_ptr_const_s8, conv2d_158_t_out_0_shape_ch_const_u16, conv2d_158_t_weight_1_ptr_const_s32, conv2d_158_t_in_0_fmt_zero_const_s8, conv2d_158_t_out_0_fmt_zero_const_s8, conv2d_158_t_in_0_fmt_scale_const_f32, conv2d_158_t_out_0_fmt_scale_const_f32, conv2d_158_t_weight_0_fmt_scale_const_f32, conv2d_158_l_out_ch_format_const_layer_format_type, conv2d_158_t_out_0_ptr_s8, 1, 512, conv2d_158_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(158, 1, {(stai_ptr) conv2d_158_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_158 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_159_pad_before */
  {
      const ai_ptr conv2d_159_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 352024);
    ai_ptr conv2d_159_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 20252);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(159, 1, {(stai_ptr) conv2d_159_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_159_pad_before_t_in_0_ptr_const_ptr, conv2d_159_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_159_pad_before_v_pad_constant_value_const_s8), conv2d_159_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_159_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(3968), (ai_i32)(3968), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(159, 1, {(stai_ptr) conv2d_159_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_159_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_159 */
  {
      const ai_i8* conv2d_159_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 20252);
    const ai_i8* conv2d_159_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1153700);
    const ai_i32* conv2d_159_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1154276);
    ai_i8* conv2d_159_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 582424);
    ai_i16* conv2d_159_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 266268);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(159, 1, {(stai_ptr) conv2d_159_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_159_t_in_0_ptr_const_s8, conv2d_159_t_in_0_shape_w_const_u16, conv2d_159_t_in_0_shape_h_const_u16, conv2d_159_t_in_0_shape_ch_const_u16, conv2d_159_t_weight_0_ptr_const_s8, conv2d_159_l_stride_1_const_u16, conv2d_159_l_stride_0_const_u16, conv2d_159_t_weight_1_ptr_const_s32, conv2d_159_t_in_0_fmt_zero_const_s8, conv2d_159_t_out_0_fmt_zero_const_s8, conv2d_159_t_in_0_fmt_scale_const_f32, conv2d_159_t_out_0_fmt_scale_const_f32, conv2d_159_t_weight_0_fmt_scale_const_f32, conv2d_159_t_out_0_ptr_s8, conv2d_159_t_out_0_shape_w_const_u16, conv2d_159_t_out_0_shape_h_const_u16, 0, 4976, conv2d_159_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(159, 1, {(stai_ptr) conv2d_159_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_159 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_160 */
  {
      const ai_i8* conv2d_160_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 582424);
    const ai_i8* conv2d_160_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1154532);
    const ai_i32* conv2d_160_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1158628);
    ai_i8* conv2d_160_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 20252);
    ai_i16* conv2d_160_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(160, 1, {(stai_ptr) conv2d_160_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_160_t_in_0_ptr_const_s8, conv2d_160_t_in_0_shape_w_const_u16, conv2d_160_t_in_0_shape_h_const_u16, conv2d_160_l_stride_1_const_u16, conv2d_160_l_stride_0_const_u16, conv2d_160_t_in_0_shape_ch_const_u16, conv2d_160_t_weight_0_ptr_const_s8, conv2d_160_t_out_0_shape_ch_const_u16, conv2d_160_t_weight_1_ptr_const_s32, conv2d_160_t_in_0_fmt_zero_const_s8, conv2d_160_t_out_0_fmt_zero_const_s8, conv2d_160_t_in_0_fmt_scale_const_f32, conv2d_160_t_out_0_fmt_scale_const_f32, conv2d_160_t_weight_0_fmt_scale_const_f32, conv2d_160_l_out_ch_format_const_layer_format_type, conv2d_160_t_out_0_ptr_s8, 1, 512, conv2d_160_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(160, 1, {(stai_ptr) conv2d_160_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_160 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_161_pad_before */
  {
      const ai_ptr conv2d_161_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 20252);
    ai_ptr conv2d_161_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 582424);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(161, 1, {(stai_ptr) conv2d_161_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_161_pad_before_t_in_0_ptr_const_ptr, conv2d_161_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_161_pad_before_v_pad_constant_value_const_s8), conv2d_161_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_161_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(3968), (ai_i32)(3968), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(161, 1, {(stai_ptr) conv2d_161_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_161_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_161 */
  {
      const ai_i8* conv2d_161_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 582424);
    const ai_i8* conv2d_161_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1158884);
    const ai_i32* conv2d_161_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1159460);
    ai_i8* conv2d_161_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 25228);
    ai_i16* conv2d_161_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 20252);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(161, 1, {(stai_ptr) conv2d_161_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_161_t_in_0_ptr_const_s8, conv2d_161_t_in_0_shape_w_const_u16, conv2d_161_t_in_0_shape_h_const_u16, conv2d_161_t_in_0_shape_ch_const_u16, conv2d_161_t_weight_0_ptr_const_s8, conv2d_161_l_stride_1_const_u16, conv2d_161_l_stride_0_const_u16, conv2d_161_t_weight_1_ptr_const_s32, conv2d_161_t_in_0_fmt_zero_const_s8, conv2d_161_t_out_0_fmt_zero_const_s8, conv2d_161_t_in_0_fmt_scale_const_f32, conv2d_161_t_out_0_fmt_scale_const_f32, conv2d_161_t_weight_0_fmt_scale_const_f32, conv2d_161_t_out_0_ptr_s8, conv2d_161_t_out_0_shape_w_const_u16, conv2d_161_t_out_0_shape_h_const_u16, 0, 4976, conv2d_161_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(161, 1, {(stai_ptr) conv2d_161_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_161 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_162 */
  {
      const ai_i8* conv2d_162_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 25228);
    const ai_i8* conv2d_162_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1159716);
    const ai_i32* conv2d_162_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1163812);
    ai_i8* conv2d_162_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 582424);
    ai_i16* conv2d_162_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(162, 1, {(stai_ptr) conv2d_162_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_162_t_in_0_ptr_const_s8, conv2d_162_t_in_0_shape_w_const_u16, conv2d_162_t_in_0_shape_h_const_u16, conv2d_162_l_stride_1_const_u16, conv2d_162_l_stride_0_const_u16, conv2d_162_t_in_0_shape_ch_const_u16, conv2d_162_t_weight_0_ptr_const_s8, conv2d_162_t_out_0_shape_ch_const_u16, conv2d_162_t_weight_1_ptr_const_s32, conv2d_162_t_in_0_fmt_zero_const_s8, conv2d_162_t_out_0_fmt_zero_const_s8, conv2d_162_t_in_0_fmt_scale_const_f32, conv2d_162_t_out_0_fmt_scale_const_f32, conv2d_162_t_weight_0_fmt_scale_const_f32, conv2d_162_l_out_ch_format_const_layer_format_type, conv2d_162_t_out_0_ptr_s8, 1, 512, conv2d_162_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(162, 1, {(stai_ptr) conv2d_162_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_162 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_163 */
  {
      const ai_i8* conv2d_163_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 582424);
    const ai_i8* conv2d_163_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1164068);
    const ai_i32* conv2d_163_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1164260);
    ai_i8* conv2d_163_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 20252);
    ai_i16* conv2d_163_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(163, 1, {(stai_ptr) conv2d_163_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_163_t_in_0_ptr_const_s8, conv2d_163_t_in_0_shape_w_const_u16, conv2d_163_t_in_0_shape_h_const_u16, conv2d_163_l_stride_1_const_u16, conv2d_163_l_stride_0_const_u16, conv2d_163_t_in_0_shape_ch_const_u16, conv2d_163_t_weight_0_ptr_const_s8, conv2d_163_t_out_0_shape_ch_const_u16, conv2d_163_t_weight_1_ptr_const_s32, conv2d_163_t_in_0_fmt_zero_const_s8, conv2d_163_t_out_0_fmt_zero_const_s8, conv2d_163_t_in_0_fmt_scale_const_f32, conv2d_163_t_out_0_fmt_scale_const_f32, conv2d_163_t_weight_0_fmt_scale_const_f32, conv2d_163_l_out_ch_format_const_layer_format_type, conv2d_163_t_out_0_ptr_s8, 1, 24, conv2d_163_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(163, 1, {(stai_ptr) conv2d_163_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_163 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_164_pad_before */
  {
      const ai_ptr conv2d_164_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 352024);
    ai_ptr conv2d_164_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 31052);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(164, 1, {(stai_ptr) conv2d_164_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_164_pad_before_t_in_0_ptr_const_ptr, conv2d_164_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_164_pad_before_v_pad_constant_value_const_s8), conv2d_164_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_164_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(3968), (ai_i32)(3968), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(164, 1, {(stai_ptr) conv2d_164_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_164_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_164 */
  {
      const ai_i8* conv2d_164_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 31052);
    const ai_i8* conv2d_164_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1164272);
    const ai_i32* conv2d_164_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1164848);
    ai_i8* conv2d_164_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 352024);
    ai_i16* conv2d_164_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 277068);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(164, 1, {(stai_ptr) conv2d_164_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_164_t_in_0_ptr_const_s8, conv2d_164_t_in_0_shape_w_const_u16, conv2d_164_t_in_0_shape_h_const_u16, conv2d_164_t_in_0_shape_ch_const_u16, conv2d_164_t_weight_0_ptr_const_s8, conv2d_164_l_stride_1_const_u16, conv2d_164_l_stride_0_const_u16, conv2d_164_t_weight_1_ptr_const_s32, conv2d_164_t_in_0_fmt_zero_const_s8, conv2d_164_t_out_0_fmt_zero_const_s8, conv2d_164_t_in_0_fmt_scale_const_f32, conv2d_164_t_out_0_fmt_scale_const_f32, conv2d_164_t_weight_0_fmt_scale_const_f32, conv2d_164_t_out_0_ptr_s8, conv2d_164_t_out_0_shape_w_const_u16, conv2d_164_t_out_0_shape_h_const_u16, 0, 4976, conv2d_164_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(164, 1, {(stai_ptr) conv2d_164_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_164 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_165 */
  {
      const ai_i8* conv2d_165_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 352024);
    const ai_i8* conv2d_165_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1165104);
    const ai_i32* conv2d_165_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1169200);
    ai_i8* conv2d_165_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 31052);
    ai_i16* conv2d_165_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(165, 1, {(stai_ptr) conv2d_165_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_165_t_in_0_ptr_const_s8, conv2d_165_t_in_0_shape_w_const_u16, conv2d_165_t_in_0_shape_h_const_u16, conv2d_165_l_stride_1_const_u16, conv2d_165_l_stride_0_const_u16, conv2d_165_t_in_0_shape_ch_const_u16, conv2d_165_t_weight_0_ptr_const_s8, conv2d_165_t_out_0_shape_ch_const_u16, conv2d_165_t_weight_1_ptr_const_s32, conv2d_165_t_in_0_fmt_zero_const_s8, conv2d_165_t_out_0_fmt_zero_const_s8, conv2d_165_t_in_0_fmt_scale_const_f32, conv2d_165_t_out_0_fmt_scale_const_f32, conv2d_165_t_weight_0_fmt_scale_const_f32, conv2d_165_l_out_ch_format_const_layer_format_type, conv2d_165_t_out_0_ptr_s8, 1, 512, conv2d_165_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(165, 1, {(stai_ptr) conv2d_165_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_165 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_166_pad_before */
  {
      const ai_ptr conv2d_166_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 31052);
    ai_ptr conv2d_166_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 352024);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(166, 1, {(stai_ptr) conv2d_166_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_166_pad_before_t_in_0_ptr_const_ptr, conv2d_166_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_166_pad_before_v_pad_constant_value_const_s8), conv2d_166_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_166_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(3840), (ai_i32)(3968), (ai_i32)(3968), (ai_i32)(64), (ai_i32)(64));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(166, 1, {(stai_ptr) conv2d_166_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_166_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_166 */
  {
      const ai_i8* conv2d_166_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 352024);
    const ai_i8* conv2d_166_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1169456);
    const ai_i32* conv2d_166_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1170032);
    ai_i8* conv2d_166_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 36028);
    ai_i16* conv2d_166_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 31052);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(166, 1, {(stai_ptr) conv2d_166_t_in_0_ptr_const_s8});
    
  forward_lite_dw_3x3_sssa8_ch(conv2d_166_t_in_0_ptr_const_s8, conv2d_166_t_in_0_shape_w_const_u16, conv2d_166_t_in_0_shape_h_const_u16, conv2d_166_t_in_0_shape_ch_const_u16, conv2d_166_t_weight_0_ptr_const_s8, conv2d_166_l_stride_1_const_u16, conv2d_166_l_stride_0_const_u16, conv2d_166_t_weight_1_ptr_const_s32, conv2d_166_t_in_0_fmt_zero_const_s8, conv2d_166_t_out_0_fmt_zero_const_s8, conv2d_166_t_in_0_fmt_scale_const_f32, conv2d_166_t_out_0_fmt_scale_const_f32, conv2d_166_t_weight_0_fmt_scale_const_f32, conv2d_166_t_out_0_ptr_s8, conv2d_166_t_out_0_shape_w_const_u16, conv2d_166_t_out_0_shape_h_const_u16, 0, 4976, conv2d_166_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(166, 1, {(stai_ptr) conv2d_166_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_166 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_167 */
  {
      const ai_i8* conv2d_167_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 36028);
    const ai_i8* conv2d_167_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1170288);
    const ai_i32* conv2d_167_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1174384);
    ai_i8* conv2d_167_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 352024);
    ai_i16* conv2d_167_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(167, 1, {(stai_ptr) conv2d_167_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_167_t_in_0_ptr_const_s8, conv2d_167_t_in_0_shape_w_const_u16, conv2d_167_t_in_0_shape_h_const_u16, conv2d_167_l_stride_1_const_u16, conv2d_167_l_stride_0_const_u16, conv2d_167_t_in_0_shape_ch_const_u16, conv2d_167_t_weight_0_ptr_const_s8, conv2d_167_t_out_0_shape_ch_const_u16, conv2d_167_t_weight_1_ptr_const_s32, conv2d_167_t_in_0_fmt_zero_const_s8, conv2d_167_t_out_0_fmt_zero_const_s8, conv2d_167_t_in_0_fmt_scale_const_f32, conv2d_167_t_out_0_fmt_scale_const_f32, conv2d_167_t_weight_0_fmt_scale_const_f32, conv2d_167_l_out_ch_format_const_layer_format_type, conv2d_167_t_out_0_ptr_s8, 1, 512, conv2d_167_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(167, 1, {(stai_ptr) conv2d_167_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_167 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_169 */
  {
      const ai_i8* conv2d_169_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 352024);
    const ai_i8* conv2d_169_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1174640);
    const ai_i32* conv2d_169_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1175408);
    ai_i8* conv2d_169_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 31052);
    ai_i16* conv2d_169_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(169, 1, {(stai_ptr) conv2d_169_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_169_t_in_0_ptr_const_s8, conv2d_169_t_in_0_shape_w_const_u16, conv2d_169_t_in_0_shape_h_const_u16, conv2d_169_l_stride_1_const_u16, conv2d_169_l_stride_0_const_u16, conv2d_169_t_in_0_shape_ch_const_u16, conv2d_169_t_weight_0_ptr_const_s8, conv2d_169_t_out_0_shape_ch_const_u16, conv2d_169_t_weight_1_ptr_const_s32, conv2d_169_t_in_0_fmt_zero_const_s8, conv2d_169_t_out_0_fmt_zero_const_s8, conv2d_169_t_in_0_fmt_scale_const_f32, conv2d_169_t_out_0_fmt_scale_const_f32, conv2d_169_t_weight_0_fmt_scale_const_f32, conv2d_169_l_out_ch_format_const_layer_format_type, conv2d_169_t_out_0_ptr_s8, 1, 96, conv2d_169_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(169, 1, {(stai_ptr) conv2d_169_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_169 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_168 */
  {
      const ai_i8* conv2d_168_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 352024);
    const ai_i8* conv2d_168_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 1175456);
    const ai_i32* conv2d_168_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 1175648);
    ai_i8* conv2d_168_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 74252);
    ai_i16* conv2d_168_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(168, 1, {(stai_ptr) conv2d_168_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_168_t_in_0_ptr_const_s8, conv2d_168_t_in_0_shape_w_const_u16, conv2d_168_t_in_0_shape_h_const_u16, conv2d_168_l_stride_1_const_u16, conv2d_168_l_stride_0_const_u16, conv2d_168_t_in_0_shape_ch_const_u16, conv2d_168_t_weight_0_ptr_const_s8, conv2d_168_t_out_0_shape_ch_const_u16, conv2d_168_t_weight_1_ptr_const_s32, conv2d_168_t_in_0_fmt_zero_const_s8, conv2d_168_t_out_0_fmt_zero_const_s8, conv2d_168_t_in_0_fmt_scale_const_f32, conv2d_168_t_out_0_fmt_scale_const_f32, conv2d_168_t_weight_0_fmt_scale_const_f32, conv2d_168_l_out_ch_format_const_layer_format_type, conv2d_168_t_out_0_ptr_s8, 1, 24, conv2d_168_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(168, 1, {(stai_ptr) conv2d_168_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_168 */
  /* LITE_KERNEL_SECTION BEGIN concat_170 */
  {
    
  forward_lite_concat_concat_170(net_ctx);
  }
  /* LITE_KERNEL_SECTION END concat_170 */
  /* LITE_KERNEL_SECTION BEGIN conversion_171 */
  {
      const ai_i8* conversion_171_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 85052);
    ai_float* conversion_171_t_out_0_ptr_f32 = (ai_float*)(net_ctx->_outputs[1] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(171, 1, {(stai_ptr) conversion_171_t_in_0_ptr_const_s8});
    
  forward_lite_node_convert_integer_is8of32(conversion_171_t_in_0_ptr_const_s8, conversion_171_t_out_0_ptr_f32, conversion_171_t_out_0_shape_h_w_ch_d_prod_const_u32, conversion_171_t_in_0_fmt_scale_const_f32, conversion_171_t_in_0_fmt_zero_const_s8);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(171, 1, {(stai_ptr) conversion_171_t_out_0_ptr_f32});
  }
  /* LITE_KERNEL_SECTION END conversion_171 */
  return net_ctx->_return_code;
}

/*****************************************************************************/
/*  Getters APIs Section  */
STAI_API_ENTRY
stai_size stai_network_get_context_size()
{
  return (stai_size)STAI_NETWORK_CONTEXT_SIZE;
}

#if defined(HAVE_NETWORK_INFO)
STAI_API_ENTRY
stai_return_code stai_network_get_info(
  stai_network* network,
  stai_network_info* info)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, info==NULL, STAI_ERROR_NETWORK_INVALID_INFO, net_ctx->_return_code)

  // Copy of network info struct
  *info = g_network_info;

  return STAI_SUCCESS;
}
#endif


STAI_API_ENTRY
stai_return_code stai_network_get_activations(
  stai_network* network, stai_ptr* activations, stai_size* n_activations)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  _STAI_SET_ERROR(net_ctx, !n_activations, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  *n_activations = STAI_NETWORK_ACTIVATIONS_NUM;
for (stai_size idx=0; activations && (idx<STAI_NETWORK_ACTIVATIONS_NUM); idx++) {
    // get address of the activations buffers
    activations[idx] = net_ctx->_activations[idx];
  }return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_weights(
  stai_network* network, stai_ptr* weights, stai_size* n_weights)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !n_weights, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  *n_weights = STAI_NETWORK_WEIGHTS_NUM;
for (stai_size idx=0; weights && (idx<STAI_NETWORK_WEIGHTS_NUM); idx++) {
    // get address of the weights buffers
    weights[idx] = net_ctx->_weights[idx];
  }return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_inputs(
  stai_network* network, stai_ptr* inputs, stai_size* n_inputs)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !n_inputs, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  *n_inputs = STAI_NETWORK_IN_NUM;
  for (stai_size idx=0; inputs && (idx<STAI_NETWORK_IN_NUM); idx++) {
    inputs[idx] = net_ctx->_inputs[idx];
  }
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_outputs(
  stai_network* network, stai_ptr* outputs, stai_size* n_outputs)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !n_outputs, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  *n_outputs = STAI_NETWORK_OUT_NUM;
  for (stai_size idx=0; outputs && (idx<STAI_NETWORK_OUT_NUM); idx++) {
    outputs[idx] = net_ctx->_outputs[idx];
  }
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_error(
  stai_network* network)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  /* return 1st generated error or STAI_SUCCESS if no errors so far */
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_states(
  stai_network* network, stai_ptr* states, stai_size* n_states)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !n_states, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  /* get the number of internals states (supporting multi-heap also for internal states) */
  *n_states = STAI_NETWORK_STATES_NUM;

  STAI_UNUSED(states)
return net_ctx->_return_code;
}


/*****************************************************************************/
/*  Setters APIs Section  */

STAI_API_ENTRY
stai_return_code stai_network_set_activations(
  stai_network* network,
  const stai_ptr* activations,
  const stai_size n_activations)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
const uintptr_t _activations_alignment[] = STAI_NETWORK_ACTIVATIONS_ALIGNMENTS;
  STAI_PRINT("  [stai_network_set_activations] network(%p) activations[%d]: %p\n\n", net_ctx, n_activations, activations)
  _STAI_SET_ERROR(net_ctx, !activations,
                  STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, n_activations!=STAI_NETWORK_ACTIVATIONS_NUM,
                  STAI_ERROR_NETWORK_INVALID_ACTIVATIONS_NUM, net_ctx->_return_code)

  for (stai_size idx=0; activations && idx<STAI_NETWORK_ACTIVATIONS_NUM; idx++) {
    STAI_PRINT("  activation[%d]: %p\n", idx, activations[idx])
    _STAI_SET_ERROR(net_ctx, activations[idx]==NULL,
                    STAI_ERROR_NETWORK_INVALID_ACTIVATIONS_PTR, net_ctx->_return_code)
    _STAI_SET_ERROR(net_ctx, ((uintptr_t)activations[idx]) & (_activations_alignment[idx]-1),
                    STAI_ERROR_INVALID_BUFFER_ALIGNMENT, net_ctx->_return_code)
    net_ctx->_activations[idx] = activations[idx];
  }
  net_ctx->_inputs[0] = activations[0] + 260288;

  net_ctx->_outputs[0] = activations[0] + 4052;

  net_ctx->_outputs[1] = activations[0] + 352024;

  net_ctx->_outputs[2] = activations[0] + 287224;
_stai_network_check(net_ctx);
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_set_weights(
  stai_network* network,
  const stai_ptr* weights,
  const stai_size n_weights)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
const uintptr_t _weights_alignment[] = STAI_NETWORK_WEIGHTS_ALIGNMENTS;
  _STAI_SET_ERROR(net_ctx, !weights,
                  STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, n_weights!=STAI_NETWORK_WEIGHTS_NUM,
                  STAI_ERROR_NETWORK_INVALID_WEIGHTS_NUM, net_ctx->_return_code)
  for (stai_size idx=0; weights && idx<STAI_NETWORK_WEIGHTS_NUM; idx++) {
    STAI_PRINT("  weight[%d]: %p\n", idx, weights[idx])
    _STAI_SET_ERROR(net_ctx, weights[idx]==NULL,
                    STAI_ERROR_NETWORK_INVALID_WEIGHTS_PTR, net_ctx->_return_code)
    _STAI_SET_ERROR(net_ctx, ((uintptr_t)weights[idx]) & (_weights_alignment[idx]-1),
                    STAI_ERROR_INVALID_BUFFER_ALIGNMENT, net_ctx->_return_code)
    net_ctx->_weights[idx] = weights[idx];
  }_stai_network_check(net_ctx);
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_set_inputs(
  stai_network* network,
  const stai_ptr* inputs,
  const stai_size n_inputs)
{
  const uintptr_t _inputs_alignment[] = STAI_NETWORK_IN_ALIGNMENTS;
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !inputs,
                  STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, n_inputs!=STAI_NETWORK_IN_NUM,
                  STAI_ERROR_NETWORK_INVALID_IN_NUM, net_ctx->_return_code)

  for (stai_size idx=0; inputs && idx<STAI_NETWORK_IN_NUM; idx++) {
    STAI_PRINT("  input[%d]: %p\n", idx, inputs[idx])
    _STAI_SET_ERROR(net_ctx, inputs[idx]==NULL,
                    STAI_ERROR_NETWORK_INVALID_IN_PTR, net_ctx->_return_code)
    _STAI_SET_ERROR(net_ctx, ((uintptr_t)inputs[idx]) & (_inputs_alignment[idx]-1),
                    STAI_ERROR_INVALID_BUFFER_ALIGNMENT, net_ctx->_return_code)
    net_ctx->_inputs[idx] = inputs[idx];
  }

  _stai_network_check(net_ctx);
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_set_outputs(
  stai_network* network,
  const stai_ptr* outputs,
  const stai_size n_outputs)
{
  const uintptr_t _outputs_alignment[] = STAI_NETWORK_OUT_ALIGNMENTS;
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !outputs,
                  STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, n_outputs!=STAI_NETWORK_OUT_NUM,
                  STAI_ERROR_NETWORK_INVALID_OUT_NUM, net_ctx->_return_code)

  for (stai_size idx=0; outputs && idx<n_outputs; idx++) {
    STAI_PRINT("  output[%d]: %p\n", idx, outputs[idx])
    _STAI_SET_ERROR(net_ctx, outputs[idx]==NULL,
                    STAI_ERROR_NETWORK_INVALID_OUT_PTR, net_ctx->_return_code)
    _STAI_SET_ERROR(net_ctx, ((uintptr_t)outputs[idx]) & (_outputs_alignment[idx]-1),
                    STAI_ERROR_INVALID_BUFFER_ALIGNMENT, net_ctx->_return_code)
    net_ctx->_outputs[idx] = outputs[idx];
  }

  _stai_network_check(net_ctx);
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_set_states(
  stai_network* network,
  const stai_ptr* states,
  const stai_size n_states)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  STAI_UNUSED(states)
  STAI_UNUSED(n_states)
_stai_network_check(net_ctx);
  return net_ctx->_return_code;
}

STAI_API_ENTRY
stai_return_code stai_network_set_callback(
  stai_network* network, const stai_event_cb cb, void* cb_cookie)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  STAI_PRINT("  set_callback %p cb %p cookie %p\n", net_ctx, cb, cb_cookie)
  // _STAI_SET_ERROR(net_ctx, cb==NULL, STAI_ERROR_NETWORK_INVALID_CALLBACK, net_ctx->_return_code)
  net_ctx->_callback = cb;
  net_ctx->_callback_cookie = cb_cookie;
  return net_ctx->_return_code;
}

#undef _STAI_SET_ERROR
#undef _STAI_CONTEXT_ALIGNMENT
#undef _STAI_CONTEXT_ACQUIRE
#undef _STAI_NETWORK_EVENT_NODE_START_CB
#undef _STAI_NETWORK_EVENT_NODE_STOP_CB
#undef _STAI_NETWORK_MODEL_SIGNATURE
#undef _STAI_NETWORK_DATETIME
#undef _STAI_NETWORK_COMPILE_DATETIME

