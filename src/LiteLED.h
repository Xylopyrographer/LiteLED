//
/*
    ESP32 driver library for various types of clockless RGB LED strips using the RMT and PARLIO peripherals.
*/

#ifndef __LITELED_H__
#define __LITELED_H__

// version defines - update these when making a new release
#define LITELED_VERSION_MAJOR 3
#define LITELED_VERSION_MINOR 3
#define LITELED_VERSION_PATCH 2

// do not change the following 4 macros - these are used to construct the version string and number from the major, minor and patch defines above
#define _LL_STR(x)          #x
#define _LL_VER(a, b, c)    _LL_STR(a) "." _LL_STR(b) "." _LL_STR(c)
#define LITELED_VERSION_STR _LL_VER( LITELED_VERSION_MAJOR, LITELED_VERSION_MINOR, LITELED_VERSION_PATCH )
#define LITELED_VERSION     ( LITELED_VERSION_MAJOR * 10000 + LITELED_VERSION_MINOR * 100 + LITELED_VERSION_PATCH )

#include <Arduino.h>

// check for ESP32
static_assert( ARDUINO_ARCH_ESP32, "LiteLED: This library requires an ESP32 family microcontroller." );

// check for arduino-esp32 core compatibility
static_assert( !( ESP_ARDUINO_VERSION < ESP_ARDUINO_VERSION_VAL( 2, 0, 3 ) ||
                  ( ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL( 3, 0, 0 ) &&
                    ESP_ARDUINO_VERSION <= ESP_ARDUINO_VERSION_VAL( 3, 0, 2 ) ) ),
               "LiteLED: This library is not compatible with this version of the arduino-esp32 core. See the library documentation for options." );

static_assert( !( ( ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL( 2, 0, 3 ) && ESP_ARDUINO_VERSION <= ESP_ARDUINO_VERSION_VAL( 2, 0, 17 ) ) ||
                  ( ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL( 3, 0, 3 ) && ESP_ARDUINO_VERSION < ESP_ARDUINO_VERSION_VAL( 3, 1, 0 ) ) ),
               "LiteLED: LiteLED version 1.2.1 is required for this version of the arduino-esp32 core. See the library documentation for options." );

// check for RMT support
#ifndef SOC_RMT_SUPPORTED
    #define SOC_RMT_SUPPORTED 0
#endif
static_assert( SOC_RMT_SUPPORTED, "LiteLED: Use of this library requires an ESP32 with an RMT peripheral." );

// check for PARLIO support (used by LiteLEDpio / LiteLEDpioGroup; not required for LiteLED)
#ifndef SOC_PARLIO_SUPPORTED
    #define SOC_PARLIO_SUPPORTED 0
#endif
#if SOC_PARLIO_SUPPORTED
// The PARLIO TX driver API (parlio_new_tx_unit et al.) requires IDF 5.x,
// which corresponds to arduino-esp32 3.0.0 and later.
static_assert( ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL( 3, 0, 0 ),
               "LiteLED: LiteLEDpio and LiteLEDpioGroup require arduino-esp32 3.0.0 or later (IDF 5.x)." );
#endif

// check if the RMT supports DMA
#ifdef SOC_RMT_SUPPORT_DMA
    #define LL_DMA_SUPPORT SOC_RMT_SUPPORT_DMA
#else
    #define LL_DMA_SUPPORT 0
    #warning "LiteLED: Selected ESP32 model does not support RMT DMA access. Use of RMT DMA will be disabled."
#endif

// check for RMT interrupt priority support
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL( 5, 1,2 )
    #define LL_INT_PRIORITY_SUPPORT 1
#else
    #define LL_INT_PRIORITY_SUPPORT 0
    #warning "LiteLED: This version of the core does not support setting of RMT interrupt priority. Default will be used."
#endif

#include "driver/rmt_tx.h"
#if SOC_PARLIO_SUPPORTED
    #include "driver/parlio_tx.h"
#endif
#include "llrgb.h"

// Forward declaration for C linkage
#ifdef __cplusplus
extern "C" {
#endif
#include "esp32-hal-periman.h"
#ifdef __cplusplus
}
#endif

enum led_strip_type_t {
    /* note: if this enum is modified, must also
    change led_type[] in 'llrmt.h' to match */
    LED_STRIP_WS2812 = 0,
    LED_STRIP_WS2812_RGB,
    LED_STRIP_SK6812,
    LED_STRIP_APA106,
    LED_STRIP_SM16703,
    LED_STRIP_WS281XV7,     /* WorldSemi WS281x family, timing per the WS2812B V7 datasheet. GRB order; RGB parts use setOrder(). */
    LED_STRIP_APA106R2,     /* APA106 with the datasheet timing (350/1360/1360/350 ns). RGB order. LED_STRIP_APA106 is unchanged. R = LiteLED revision (V is an OEM datasheet version). */
    LED_STRIP_CUSTOM,       /* user-supplied timing; see ll_custom_timing_t. */
    LED_STRIP_TYPE_MAX
};

enum color_order_t {
    /* note: if this enum is modified, must also
    change col_ord[] in 'llrmt.h' to match */
    ORDER_RGB = 0,
    ORDER_RBG,
    ORDER_GRB,
    ORDER_GBR,
    ORDER_BRG,
    ORDER_BGR,
    ORDER_MAX   // not a valid colour order, used to mark the end of the enum
};

typedef struct {
    rmt_tx_channel_config_t     led_chan_config;    /* RMT channel configuration for the LED strip. */
    rmt_transmit_config_t       led_tx_config;      /* RMT transmit configuration */
    rmt_channel_handle_t        led_chan = NULL;    /* RMT channel allocated by the RMT driver */
    rmt_simple_encoder_config_t led_encoder_cfg;    /* RMT encoder configuration */
    rmt_encoder_handle_t        led_encoder = NULL; /* RMT encoder handle */
    size_t                      enc_pos;            /* position in the LED data buffer */
} led_strip_cfg_t;

typedef struct {
    rmt_symbol_word_t led_0;
    rmt_symbol_word_t led_1;
    rmt_symbol_word_t led_reset;
    color_order_t order;
} led_params_t;

// User-defined LED timing for LED types not covered by led_strip_type_t.
// All times are in nanoseconds except reset_us (microseconds).
//   bit 0 = T0H high then T0L low;  bit 1 = T1H high then T1L low
// Each time is rounded to the nearest RMT tick (1 / resolution_hz).
// The default 40 MHz resolution gives a 25 ns tick.
#define LL_CUSTOM_DEFAULT_RESOLUTION_HZ 40000000UL
typedef struct {
    uint32_t t0h_ns = 0;
    uint32_t t0l_ns = 0;
    uint32_t t1h_ns = 0;
    uint32_t t1l_ns = 0;
    uint32_t reset_us = 0;
    uint32_t resolution_hz = LL_CUSTOM_DEFAULT_RESOLUTION_HZ;   /* RMT driver only; PARLIO chooses its own clock */
    uint32_t parlio_tolerance_ns = 25;  /* PARLIO driver only: max allowed error of any of T0H/T0L/T1H/T1L */
} ll_custom_timing_t;

// PARLIO timing: each LED bit is sent as a run of samples at clk_hz
typedef struct {
    uint32_t      clk_hz;           /* PARLIO output clock frequency (Hz) */
    uint8_t       n0h, n0l;         /* samples high / low for LED data 0 */
    uint8_t       n1h, n1l;         /* samples high / low for LED data 1 */
    uint8_t       samples_per_bit;  /* samples per LED bit = max( n0h + n0l, n1h + n1l ); shorter bit is padded low */
    uint32_t      reset_samples;    /* low samples appended after the data (reset / latch) */
    color_order_t order;            /* LED colour order */
} parlio_led_params_t;

// PARLIO hardware configuration (used by LiteLEDpio only)
#if SOC_PARLIO_SUPPORTED
typedef struct {
    parlio_tx_unit_handle_t     parlio_chan;      /* PARLIO TX unit handle */
    uint8_t                    *parlio_buf;       /* DMA-capable pre-encoded bitstream */
    size_t                      parlio_buf_bytes; /* size of the encoded bitstream in bytes */
} parlio_strip_cfg_t;
#endif

typedef struct {
    uint8_t *buf;
    size_t length;
    uint8_t brightness;
    uint8_t bright_act;
    uint8_t gpio;
    uint8_t type;
    bool is_rgbw;
    bool auto_w;
    bool use_psram;
    led_strip_cfg_t stripCfg;
    led_params_t params = {};       /* RMT timing + colour order; used only when type >= LED_STRIP_WS281XV7 */
    parlio_led_params_t pio = {};   /* PARLIO timing + colour order; used only when type >= LED_STRIP_WS281XV7 */
    uint32_t resolution_hz = 0;     /* RMT tick rate; 0 = library default (10 MHz table types) */
    esp_err_t timing_err = ESP_OK;  /* result of custom timing validation, reported by begin() */
    color_order_t custom_order = ORDER_GRB;  /* colour order set with setOrder() for this strip only; used when use_custom_order is true */
    bool use_custom_order = false;  /* false: use the order of the LED type (ll_strip_params()) */
} led_strip_t;

// PARLIO group structs — must follow led_strip_t (parlio_lane_t embeds one)
#if SOC_PARLIO_SUPPORTED
// LiteLED drives the PARLIO unit 8 bits wide (one byte per clock), so a LiteLEDpioGroup has at most 8 lanes,
// even on SoCs whose PARLIO TX unit is 16 bits wide (ESP32-C6, ESP32-P4).
#define LL_PARLIO_MAX_LANES  ( ( PARLIO_TX_UNIT_MAX_DATA_WIDTH ) < 8 ? ( PARLIO_TX_UNIT_MAX_DATA_WIDTH ) : 8 )

// Per-lane state for LiteLEDpioGroup (one entry per PARLIO bit lane)
typedef struct {
    led_strip_t   strip;     /* pixel colour buffer and LED metadata for this lane */
    bool          assigned;  /* true once addStrip() claims this lane */
} parlio_lane_t;

// Group hardware configuration — owns the PARLIO TX unit and shared DMA buffer,
// plus per-lane pixel colour buffers for up to PARLIO_TX_UNIT_MAX_DATA_WIDTH strips.
typedef struct {
    parlio_tx_unit_handle_t  parlio_chan;                              /* PARLIO TX unit handle */
    uint8_t                 *parlio_buf;                              /* shared DMA bitstream */
    size_t                   parlio_buf_bytes;                        /* size of the DMA buffer */
    parlio_lane_t            lanes[ PARLIO_TX_UNIT_MAX_DATA_WIDTH ];  /* per-lane state */
    uint8_t                  lane_count;                              /* number of assigned lanes */
} parlio_group_cfg_t;
#endif


// defines for setting the led encoder DMA usage
enum ll_dma_t : uint32_t {
    DMA_ON = 1,
    DMA_OFF = 0,
    DMA_DEFAULT = DMA_OFF   // Default is OFF to preserve DMA channels for user applications
};

// defines for setting the led encoder callback interrupt priority level
enum ll_priority_t : int {
    PRIORITY_DEFAULT = 0,
    PRIORITY_HIGH = 1,
    PRIORITY_MED = 2,
    PRIORITY_LOW = 3
};

// defines for PSRAM buffer allocation preference
enum ll_psram_t : uint32_t {
    PSRAM_ENABLE = 1,
    PSRAM_DISABLE = 0,
    PSRAM_AUTO = 2  // Automatically use PSRAM if available
};

// Inline helper functions for capability checking
namespace LiteLED_Utils {
    // Check if DMA is supported on this chip at compile time
    constexpr bool isDmaSupported() {
        return LL_DMA_SUPPORT != 0;
    }

    // Check if interrupt priority setting is supported at compile time
    constexpr bool isPrioritySupported() {
        return LL_INT_PRIORITY_SUPPORT != 0;
    }
}

class LiteLED {
  public:
    // @brief Class constructor. Set the LED parameters for the RMT driver
    // @param led_type Enumerated value for the type of LED's in the strip
    // @param rgbw Set true if the strip is RGBW type
    // @return 'ESP_OK' on success
    LiteLED( led_strip_type_t led_type, bool rgbw );

    // @brief Class constructor for an LED type not in led_strip_type_t. RMT driver only.
    // @param timing User-defined bit and reset timing. See ll_custom_timing_t.
    // @param order Colour order of the LED
    // @param rgbw Set true if the strip is RGBW type
    // @note Invalid timing (a time that rounds to 0 or exceeds the RMT range) is
    //       reported as ESP_ERR_INVALID_ARG by begin().
    LiteLED( const ll_custom_timing_t &timing, color_order_t order, bool rgbw );
    ~LiteLED();

    // @brief Initialize the strip
    // @param data_pin GPIO pin connected to the DIN pin of the strip
    // @param length Number of LED's in the strip
    // @param auto_w Optional. Only used for RGBW strips. Set false to not use the automatic W channel value set by the library
    // @return 'ESP_OK' on success
    esp_err_t begin( uint8_t data_pin, size_t length, bool auto_w = true );

    // @brief Initialize the strip with PSRAM option
    // @param data_pin GPIO pin connected to the DIN pin of the strip
    // @param length Number of LED's in the strip
    // @param psram_flag Enumerated value that sets the PSRAM usage preference for the LED buffer
    // @param auto_w Optional. Only used for RGBW strips. Set false to not use the automatic W channel value set by the library
    // @return 'ESP_OK' on success
    esp_err_t begin( uint8_t data_pin, size_t length, ll_psram_t psram_flag, bool auto_w = true );

    // @brief Initialize the strip with DMA, interrupt priority and PSRAM options
    // @param data_pin GPIO pin connected to the DIN pin of the strip
    // @param length Number of LED's in the strip
    // @param dma_flag Enumerated value that sets the DMA usage of the led encoder
    // @param priority Enumerated value that sets the interrupt priority of led encoder callback
    // @param psram_flag Enumerated value that sets the PSRAM usage preference for the LED buffer
    // @param auto_w Optional. Only used for RGBW strips. Set false to not use the automatic W channel value set by the library
    // @return 'ESP_OK' on success
    esp_err_t begin( uint8_t data_pin, size_t length, ll_dma_t dma_flag, ll_priority_t priority, ll_psram_t psram_flag, bool auto_w = true );

    // @brief Flush the the LED buffer to the strip
    esp_err_t show();

    // @brief Set color of single LED in strip, optionally flush the buffer to the strip
    // @param num Position of the LED in the strip, 0-based
    // @param color rgb_t or crgb_t Color to set the LED to
    // @param show Optional. Set true to flush the buffer to the strip before returning
    // @return 'ESP_OK' on success
    esp_err_t setPixel( size_t num, rgb_t color, bool show = false );
    esp_err_t setPixel( size_t num, crgb_t color, bool show = false );

    // @brief Set colors of multiple consecutive LEDs, optionally flush the buffer to the strip
    // @param start First LED index, 0-based
    // @param len The number of consecutive LEDs in the strip to which we are writing
    // @param data Pointer to data. Layout must match the color type
    // @param show Optional. Set true to flush the buffer to the strip before returning
    // @return 'ESP_OK' on success
    esp_err_t setPixels( size_t start, size_t len, rgb_t *data, bool show = false );
    esp_err_t setPixels( size_t start, size_t len, crgb_t *data, bool show = false );

    // @brief Set the entire strip to a color, optionally flush the buffer to the LEDs
    // @param color rgb_t or crgb_t Colour value to set the strip to
    // @param show Optional. Set true to flush the buffer to the strip before returning
    // @return 'ESP_OK' on success
    esp_err_t fill( rgb_t color, bool show = false );
    esp_err_t fill( crgb_t color, bool show = false );

    // @brief Clear the strip buffer, optionally flush the buffer to the strip
    // @param show Optional. Set true to flush the buffer to the strip before returning
    // @return 'ESP_OK' on success
    esp_err_t clear( bool show = 0 );

    // @brief Set the intensity of the LEDs, optionally flush the buffer to the strip
    // @param bright Brightness value, 0-255
    // @param show Optional. Set true to set strip intensity to 'bright' before returning
    // @return 'ESP_OK' on success
    esp_err_t brightness( uint8_t bright, bool show = false );

    // @brief Get the intensity value of the LEDs
    // @return The 'bright' value of the strip
    uint8_t getBrightness();

    // @brief Get, in rgb_t format, the color of a single LED in the strip
    // @param num Position of the LED in the strip, 0-based
    // @return The rgb_t color value of the LED
    rgb_t getPixel( size_t num );

    // @brief Get, in crgb_t format, the color of a single LED in strip
    // @param num Position of the LED in the strip, 0-based
    // @return The crgb_t color value of the LED
    crgb_t getPixelC( size_t num );

    // @brief Fill the strip buffer with random colors, optionally flush the buffer to the strip
    // @param show Optional. Set true to flush the buffer to the strip before returning. False if ommited.
    // @return 'ESP_OK' on success
    esp_err_t fillRandom( bool show = false );

    // @brief Set a custom order of the LED colors
    // @param led_order. Enumerated value of the color order of LED's in the strip.
    // @return 'ESP_OK' on success
    esp_err_t setOrder( color_order_t led_order = ORDER_GRB );

    // @brief Reset the color order of the LED's in the strip to its default value
    // @param None.
    // @return 'ESP_OK' on success
    esp_err_t resetOrder();

    // @brief Check if this LiteLED instance is still valid
    // @return true if the instance is valid and can be used, false if pin was reassigned
    bool isValid() const;

    // @brief Get the GPIO pin number used by this instance
    // @return GPIO pin number, or -1 if not initialized
    int getGpioPin() const {
        return theStrip.gpio >= 0 ? ( int )theStrip.gpio : -1;
    }

    // @brief Static method to check if a GPIO is available for LiteLED use
    // @param gpio_pin GPIO pin number to check
    // @return true if available, false if in use by another peripheral
    static bool isGpioAvailable( uint8_t gpio_pin );

    // @brief Static method to get count of active LiteLED instances
    // @return Number of currently active LiteLED instances
    static uint8_t getActiveInstanceCount();

    // @brief Invalidate this instance (called by registry on forced cleanup)
    void invalidate() {
        valid_instance = false;
    }

  private:
    led_strip_t theStrip;   // LED strip object for this class
    bool valid_instance;    // Fast validity check flag
    esp_err_t free();

    // @brief Check and handle potential pin conflicts before operations
    // @return ESP_OK if safe to proceed, error code otherwise
    inline esp_err_t ll_checkPinState() const {
        return valid_instance ? ESP_OK : ESP_ERR_INVALID_STATE;
    }

};   // class LiteLED
// ===========================================================================
// LiteLEDpio — PARLIO-backed driver, API-compatible with LiteLED
// Requires an ESP32 with a PARLIO peripheral (SOC_PARLIO_SUPPORTED).
// Declaration of a LiteLEDpio object on a device without PARLIO support will
// produce a compile-time error via the static_assert in the constructor.
// ===========================================================================
#if SOC_PARLIO_SUPPORTED

class LiteLEDpio {
  public:
    // @brief Class constructor. Set the LED parameters for the PARLIO driver.
    // @param led_type Enumerated value for the type of LEDs in the strip.
    // @param rgbw     Set true for RGBW type strips.
    LiteLEDpio( led_strip_type_t led_type, bool rgbw );

    // @brief Class constructor for an LED type not in led_strip_type_t.
    // @param timing User-defined timing. The PARLIO clock and samples per bit are chosen
    //               automatically: the lowest clock at which T0H/T0L/T1H/T1L are each within
    //               timing.parlio_tolerance_ns of the request. begin() returns
    //               ESP_ERR_INVALID_ARG if no clock can meet the tolerance.
    // @param order Colour order of the LED
    // @param rgbw Set true if the strip is RGBW type
    // @note Not supported by LiteLEDpioGroup.
    LiteLEDpio( const ll_custom_timing_t &timing, color_order_t order, bool rgbw );
    ~LiteLEDpio();

    // @brief Initialize the strip.
    // @param data_pin GPIO pin connected to the DIN pin of the strip.
    // @param length   Number of LEDs in the strip.
    // @param auto_w   Optional. RGBW strips only. False disables auto W channel.
    // @return ESP_OK on success.
    esp_err_t begin( uint8_t data_pin, size_t length, bool auto_w = true );

    // @brief Initialize the strip with pixel-buffer PSRAM option.
    // @param data_pin   GPIO pin connected to DIN of the strip.
    // @param length     Number of LEDs in the strip.
    // @param psram_flag PSRAM usage preference for the LED colour buffer.
    // @param auto_w     Optional. RGBW strips only.
    // @return ESP_OK on success.
    esp_err_t begin( uint8_t data_pin, size_t length, ll_psram_t psram_flag, bool auto_w = true );

    // @brief Encode the LED colour buffer and transmit via PARLIO DMA.
    esp_err_t show();

    esp_err_t setPixel( size_t num, rgb_t color, bool show = false );
    esp_err_t setPixel( size_t num, crgb_t color, bool show = false );
    esp_err_t setPixels( size_t start, size_t len, rgb_t *data, bool show = false );
    esp_err_t setPixels( size_t start, size_t len, crgb_t *data, bool show = false );
    esp_err_t fill( rgb_t color, bool show = false );
    esp_err_t fill( crgb_t color, bool show = false );
    esp_err_t clear( bool show = false );
    esp_err_t brightness( uint8_t bright, bool show = false );
    uint8_t   getBrightness();
    rgb_t     getPixel( size_t num );
    crgb_t    getPixelC( size_t num );
    esp_err_t fillRandom( bool show = false );
    esp_err_t setOrder( color_order_t led_order = ORDER_GRB );
    esp_err_t resetOrder();

    bool isValid() const;

    int getGpioPin() const {
        return theStrip.gpio >= 0 ? ( int )theStrip.gpio : -1;
    }

    static bool    isGpioAvailable( uint8_t gpio_pin );
    static uint8_t getActiveInstanceCount();

    void invalidate() {
        valid_instance = false;
    }

  private:
    led_strip_t      theStrip;      // pixel colour buffer and LED metadata
    parlio_strip_cfg_t parlioCfg;   // PARLIO hardware handles and DMA buffer
    bool             valid_instance;

    esp_err_t        free();

    inline esp_err_t ll_checkPinState() const {
        return valid_instance ? ESP_OK : ESP_ERR_INVALID_STATE;
    }
};

// ===========================================================================
// LiteLEDpioLane — thin handle for one bit-lane within a LiteLEDpioGroup.
// Owned by LiteLEDpioGroup; never constructed directly by user code.
// All pixel methods have the same signatures as LiteLED / LiteLEDpio.
// show() delegates to the parent group, sending all lanes in a single DMA
// transfer.
// ===========================================================================
class LiteLEDpioGroup;  // forward declaration

class LiteLEDpioLane {
  public:
    // @brief Encode all group lane pixel buffers and transmit via PARLIO DMA.
    // Equivalent to calling show() on the parent LiteLEDpioGroup.
    esp_err_t show();

    esp_err_t setPixel( size_t num, rgb_t color, bool show = false );
    esp_err_t setPixel( size_t num, crgb_t color, bool show = false );
    esp_err_t setPixels( size_t start, size_t len, rgb_t *data, bool show = false );
    esp_err_t setPixels( size_t start, size_t len, crgb_t *data, bool show = false );
    esp_err_t fill( rgb_t color, bool show = false );
    esp_err_t fill( crgb_t color, bool show = false );
    esp_err_t clear( bool show = false );
    esp_err_t brightness( uint8_t bright, bool show = false );
    uint8_t   getBrightness();
    rgb_t     getPixel( size_t num );
    crgb_t    getPixelC( size_t num );
    esp_err_t fillRandom( bool show = false );
    esp_err_t setOrder( color_order_t led_order = ORDER_GRB );
    esp_err_t resetOrder();

    // @brief Returns true if this lane is properly initialised.
    bool isValid() const {
        return ( _strip != nullptr && _group != nullptr );
    }

  private:
    friend class LiteLEDpioGroup;
    LiteLEDpioLane() : _strip( nullptr ), _group( nullptr ) {}
    void _init( led_strip_t *strip, LiteLEDpioGroup *group ) {
        _strip = strip;
        _group = group;
    }
    inline esp_err_t _checkState() const {
        return ( _strip && _group ) ? ESP_OK : ESP_ERR_INVALID_STATE;
    }
    led_strip_t      *_strip;   // points into parlio_group_cfg_t.lanes[n].strip
    LiteLEDpioGroup  *_group;   // back-pointer; show() delegates here
};  // class LiteLEDpioLane

// ===========================================================================
// LiteLEDpioGroup — multi-strip PARLIO driver.
//
// Owns one PARLIO TX unit and one DMA bitstream buffer shared by all lanes.
// Each strip is registered via addStrip() before begin() is called.  Every
// show() call (on the group or on any of its lanes) encodes ALL lane pixel
// buffers into the DMA buffer and performs a single PARLIO transmission,
// guaranteeing perfectly synchronised output across all strips.
//
// Constraints:
//   - All strips must use the same LED type, length and RGBW flag.
//   - Maximum concurrent strips: LL_PARLIO_MAX_LANES (8). The PARLIO TX unit is
//     driven 8 bits wide, although it is 16 bits wide on the ESP32-C6 and ESP32-P4.
//   - Only one LiteLEDpioGroup instance can be active at a time
//     (the C5, C6, H2 and P4 each have one PARLIO TX unit).
// ===========================================================================
class LiteLEDpioGroup {
  public:
    // @brief Constructor. Defines the shared LED type, strip length and RGBW
    //        flag that apply to every lane added with addStrip().
    // @param led_type  LED strip protocol (e.g., LED_STRIP_WS2812).
    // @param length    Number of LEDs in each strip (must be identical for all).
    // @param rgbw      true for RGBW strips (e.g., SK6812 RGBW).
    LiteLEDpioGroup( led_strip_type_t led_type, size_t length, bool rgbw );
    ~LiteLEDpioGroup();

    // @brief Register a strip on the next available bit lane (0, 1, 2 …).
    //        Must be called before begin().  Returns a LiteLEDpioLane reference
    //        for per-strip pixel access.  Returns a silent null lane if all
    //        lanes are already assigned.
    // @param gpio  GPIO pin connected to the strip DIN.
    LiteLEDpioLane &addStrip( uint8_t gpio );

    // @brief Register a strip on an explicit bit lane.
    //        LANE is checked at compile time against LL_PARLIO_MAX_LANES.
    // @tparam LANE  Bit-lane index (0 … LL_PARLIO_MAX_LANES-1, i.e. 0 … 7).
    // @param  gpio  GPIO pin connected to the strip DIN.
    template<uint8_t LANE>
    LiteLEDpioLane &addStrip( uint8_t gpio ) {
        static_assert( LANE < LL_PARLIO_MAX_LANES,
                       "LiteLEDpioGroup::addStrip<LANE>: lane index exceeds the "
                       "8 lanes LiteLED drives (valid lanes are 0 to 7)." );
        return _addStrip( LANE, gpio );
    }

    // @brief Allocate hardware.  Must be called after all addStrip() calls
    //        and before any pixel operations or show().
    // @param psram_flag  PSRAM preference for ALL lane pixel colour buffers.
    //                    The DMA bitstream buffer is always in internal RAM.
    // @return ESP_OK on success.
    esp_err_t begin( ll_psram_t psram_flag = PSRAM_DISABLE );

    // @brief Encode all lane pixel buffers into the shared DMA buffer and
    //        transmit.  Blocks until the full frame (including reset) is done.
    esp_err_t show();

    // @brief Set the same brightness level on every lane simultaneously.
    esp_err_t brightness( uint8_t bright, bool show = false );

    // @brief Get the current shared brightness value.
    uint8_t getBrightness();

    // @brief Access a lane by bit-lane index.  Returns a null lane if the
    //        index is out of range or the lane was never registered.
    LiteLEDpioLane &operator[]( uint8_t lane );

    bool isValid() const {
        return _valid;
    }

  private:
    LiteLEDpioLane &_addStrip( uint8_t lane_idx, uint8_t gpio );
    esp_err_t _free();

    led_strip_type_t    _type;
    size_t              _length;
    bool                _is_rgbw;
    uint8_t             _brightness;
    bool                _valid;
    parlio_group_cfg_t  _groupCfg;
    LiteLEDpioLane      _lanes[ PARLIO_TX_UNIT_MAX_DATA_WIDTH ];
    LiteLEDpioLane      _null_lane;  // silent sentinel: overcount or bad index
};  // class LiteLEDpioGroup

#endif /* SOC_PARLIO_SUPPORTED */
#endif /* __LITELED_H__ */

//  --- EOF --- //
