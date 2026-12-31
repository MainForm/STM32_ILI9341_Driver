
#include "ILI9341.hpp"

#include <array>
#include <cstdint>
#include <cstring>

#ifdef USE_FREERTOS
#include "cmsis_os.h"
#endif

#ifdef USE_HAL
[[noreturn]]
static void FatalError(const char* file, int line)
{
    __disable_irq();
    while (1) {
        // optional: LED blink, breakpoint
    }
}

#define ASSERT_PARAM(x) \
    do { if ((x) == nullptr) FatalError(__FILE__, __LINE__); } while(0)

#define DELAY_LCD(ms) HAL_Delay(ms)

#endif

#ifdef USE_FREERTOS

#include "cmsis_os.h"

#define ASSERT_PARAM(x)     configASSERT(x)
#define DELAY_LCD(ms)       osDelay(ms)

#endif

namespace TFT_LCD {
    // private method
    void ILI9341::writeCommand(const uint8_t command){
        HAL_GPIO_WritePin(config.WR.Port, config.WR.Pin, GPIO_PIN_RESET);

        HAL_GPIO_WritePin(config.CS.Port, config.CS.Pin, GPIO_PIN_RESET);

        HAL_SPI_Transmit(config.hspi, &command, 1, 10);
        HAL_GPIO_WritePin(config.CS.Port, config.CS.Pin, GPIO_PIN_SET);
    }

    void ILI9341::writeData(const uint8_t data){
        HAL_GPIO_WritePin(config.WR.Port, config.WR.Pin, GPIO_PIN_SET);

        HAL_GPIO_WritePin(config.CS.Port, config.CS.Pin, GPIO_PIN_RESET);

        HAL_SPI_Transmit(config.hspi, &data, 1, 10);

        HAL_GPIO_WritePin(config.CS.Port, config.CS.Pin, GPIO_PIN_SET);
    }

    void ILI9341::writeRegister(const uint8_t address,std::span<const uint8_t> data){
        writeCommand(address);
        
        for(const uint8_t& param : data){
            writeData(param);
        }
    }

    void ILI9341::writeRegister(const uint8_t address,std::initializer_list<uint8_t> data){
        writeRegister(address, std::span{data});
    }

    // public method
    ILI9341::ILI9341(ILI9341_Config config)
        : config{config}
    {
        ASSERT_PARAM(config.hspi != nullptr);
        ASSERT_PARAM(config.CS.Port != nullptr);
        ASSERT_PARAM(config.WR.Port != nullptr);
        ASSERT_PARAM(config.hltdc != nullptr);
    }

    /*
     * - ILI9341 Datasheet V1.13 (전원 상태도 p.218, 리셋 타이밍 p.230)
     * https://cdn-shop.adafruit.com/datasheets/ILI9341.pdf
     * - ILI9341 Application Note, 2.4 BOE 3.14" Initial Code, p.16
     * https://www.cdtech-display.com/wp-content/uploads/2025/04/ILI9341_AN_V0.9_20110422.pdf#page=16
     * - STM32 BSP ili9341_Init()의 명령 순서, 파라미터 및 대기 시간
     * https://github.com/STMicroelectronics/stm32-ili9341/blob/main/ili9341.c#L100-L219
     */
    void ILI9341::initalize(uint16_t* FrameBufferAddress){

        /* Configure LCD */
        {
            // 1. 확장 명령으로 패널 구동 전원과 타이밍 설정 (DS 8.4)
            // 0xCA는 AN 2.4와 ST에 등장하지만 DS에는 기능과 비트 정의가 없다.
            writeRegister(0xCA,         {0xC3, 0x08, 0x50});
            // DS 8.4.2 : 내부 전원 제어 B
            writeRegister(POWERB,       {0x00, 0xC1, 0x30});
            // DS 8.4.6 : 차지 펌프의 소프트 스타트와 전원 기동 순서
            writeRegister(POWER_SEQ,    {0x64, 0x03, 0x12, 0x81});
            // DS 8.4.3 : 게이트 구동 신호 간격과 사전 충전 타이밍
            writeRegister(DTCA,         {0x85, 0x00, 0x78});
            // DS 8.4.1 : 내부 전원 제어 A
            writeRegister(POWERA,       {0x39, 0x2C, 0x00, 0x34, 0x02});
            // DS 8.4.8 : 차지 펌프 승압 비율
            writeRegister(PRC,          {0x20});
            // DS 8.4.5 : 게이트 드라이버 타이밍
            writeRegister(DTCB,         {0x00, 0x00});

            // 2. 일반 표시 모드의 프레임 제어 (DS 8.3.2)
            // RGB 입력 주기는 LTDC 픽셀 클럭과 한 프레임의 전체 클럭 수로 결정된다 (DS 7.2).
            writeRegister(FRMCTR1,      {0x00, 0x1B});
            // DS 8.3.7 : ST 순서대로 B6의 첫 두 파라미터를 먼저 전송한다.
            writeRegister(DFC,          {0x0A, 0xA2});

            // 3. 패널 구동 전압과 공통 전극 전압 설정
            // DS 8.3.16 : 기준 전압 VRH
            writeRegister(POWER1,       {0x10});
            // DS 8.3.17 : 내부 승압 회로 설정
            writeRegister(POWER2,       {0x10});
            // DS 8.3.18 : 공통 전극 전압 VCOMH, VCOML
            writeRegister(VCOM1,        {0x45, 0x15});
            // DS 8.3.19 : VCOM 오프셋
            writeRegister(VCOM2,        {0x90});
            // DS 8.2.29 : 0xC8은 행·열 주소 방향과 색 순서 비트 MY, MX, BGR을 설정한다.
            writeRegister(MAC,          {0xC8});
            // DS 8.4.7  : 3감마 제어 비활성화
            writeRegister(GAMMA3_EN,    {0x00});

            // 4. LTDC가 출력하는 RGB 신호와 패널 스캔 설정 (DS 7.2, 8.3.1)
            // RGB 인터페이스 모드와 동기 신호 극성을 설정한다.
            writeRegister(RGB_INTERFACE,    {0xC2});
            // DS 8.3.7  : B6 재설정. 스캔 방향, 구동 라인 수, PCDIV까지 네 바이트를 전송한다.
            writeRegister(DFC,              {0x0A, 0xA7, 0x27, 0x04});

            // 5. 메모리 쓰기 영역 지정. 끝 주소도 포함한다.
            // DS 8.2.20 : 열 0~239 (240픽셀)
            writeRegister(COLUMN_ADDR,      {0x00, 0x00, 0x00, 0xEF});
            // DS 8.2.21 : 행 0~319 (320픽셀)
            writeRegister(PAGE_ADDR,        {0x00, 0x00, 0x01, 0x3F});
            // DS 8.3.28 : RGB 인터페이스의 표시 및 메모리 쓰기 경로 설정
            writeRegister(INTERFACE,        {0x01, 0x00, 0x06});

            // DS 8.2.22 : RAMWR로 메모리 쓰기 시작. 여기서는 SPI로 픽셀을 보내지 않는다.
            // 첫 200 ms 대기는 ST 예제를 따른다. DS에 명시된 RAMWR 필수 대기 시간은 아니다.
            writeCommand(GRAM);
            DELAY_LCD(200);

            // 6. 감마 곡선 선택 (DS 8.2.17, 14장) 및 양·음극성별 계조 보정
            writeRegister(GAMMA, {0x01});

            // DS 8.3.24, 14.3.2 : 양극성 감마 보정값 15바이트
            writeRegister(PGAMMA, {
                0x0F, 0x29, 0x24, 0x0C, 0x0E,
                0x09, 0x4E, 0x78, 0x3C, 0x09,
                0x13, 0x05, 0x17, 0x11, 0x00
            });

            // DS 8.3.25, 14.3.3 : 음극성 감마 보정값 15바이트
            writeRegister(NGAMMA, {
                0x00, 0x16, 0x1B, 0x04, 0x11,
                0x07, 0x31, 0x33, 0x42, 0x05,
                0x0C, 0x0A, 0x28, 0x2F, 0x0F
            });

            // 7. 절전 해제 (DS 8.2.12, pp.101-102 및 11장)
            // 내부 발진기와 전원 회로가 기동한다. DS의 전환 시간은 120 ms이며 ST는 200 ms 대기한다.
            writeCommand(SLEEP_OUT);
            DELAY_LCD(200);

            // DS 8.2.19 : 화면 표시 활성화
            writeCommand(DISPLAY_ON);
            // DS 8.2.22 : ST 예제와 동일하게 RAMWR 재전송
            writeCommand(GRAM);
        }

        // 8. STM32 측에서 첫 프레임 버퍼를 LTDC 레이어 0에 연결한다 (아래 setLayer 참고).
        FrameBuffer frameBuffer(FrameBufferAddress,LCD_WIDTH,LCD_HEIGHT);
        _FrameBuffer[0] = frameBuffer;

        setLayer(0,frameBuffer);
    }

    void ILI9341::setBackFrameBuffer(uint16_t* FrameBufferAddress){
        FrameBuffer backFrame(FrameBufferAddress,LCD_WIDTH,LCD_HEIGHT);

        _FrameBuffer[1] = backFrame;

        _hasBackFrame = true;
    }

    void ILI9341::setLayer(uint32_t layerIndex,const FrameBuffer& frameBuffer, uint32_t left, uint32_t top){
        LTDC_LayerCfgTypeDef Layercfg;

        /* Layer Init */
        Layercfg.WindowX0 = left;
        Layercfg.WindowX1 = left + frameBuffer.getWidth();
        Layercfg.WindowY0 = top;
        Layercfg.WindowY1 = top + frameBuffer.getHeight();
        Layercfg.PixelFormat = LTDC_PIXEL_FORMAT_RGB565;
        Layercfg.FBStartAdress = reinterpret_cast<uint32_t>(frameBuffer.getBufferAddress());
        Layercfg.Alpha = 255;

        Layercfg.Alpha0 = 0;
        Layercfg.Backcolor.Blue = 0;
        Layercfg.Backcolor.Green = 0;
        Layercfg.Backcolor.Red = 0;
        Layercfg.BlendingFactor1 = LTDC_BLENDING_FACTOR1_PAxCA;
        Layercfg.BlendingFactor2 = LTDC_BLENDING_FACTOR2_PAxCA;
        Layercfg.ImageWidth = frameBuffer.getWidth();
        Layercfg.ImageHeight = frameBuffer.getHeight();

        if(HAL_LTDC_ConfigLayer(config.hltdc, &Layercfg, layerIndex) != HAL_OK){
            ASSERT_PARAM(false);
        }

        /* Dithering activation */
        HAL_LTDC_EnableDither(config.hltdc);
    }

    void ILI9341::drawRectangle(uint32_t x, uint32_t y, uint32_t width, uint32_t height, Pixel color,bool update){
        uint32_t curFrameBufferIdx = _selectedFrameBuffer;

        if(_hasBackFrame == true){
            curFrameBufferIdx = !curFrameBufferIdx;
        }

        _FrameBuffer[curFrameBufferIdx].drawRectangle(x, y, width, height, color);
        _isUpdatedRecently = false;

        if(_hasBackFrame == true && update == true){
            updateFrame();
        }
    }

    void ILI9341::putText(std::string text, uint32_t x,uint32_t y,const sFONT& font,Pixel color,bool update){
        uint32_t curFrameBufferIdx = _selectedFrameBuffer;

        if(_hasBackFrame == true){
            curFrameBufferIdx = !curFrameBufferIdx;
        }

        _FrameBuffer[curFrameBufferIdx].putText(text, x, y, font, color);
        _isUpdatedRecently = false;

        if(_hasBackFrame == true && update == true){
            updateFrame();
        }
    }

    void ILI9341::putChar(uint8_t character,uint32_t x,uint32_t y,const sFONT& font,Pixel color,bool update){
        uint32_t curFrameBufferIdx = _selectedFrameBuffer;

        if(_hasBackFrame == true){
            curFrameBufferIdx = !curFrameBufferIdx;
        }

        _FrameBuffer[curFrameBufferIdx].putChar(character, x, y, font, color);
        _isUpdatedRecently = false;
        
        if(_hasBackFrame == true && update == true){
            updateFrame();
        }
    }

    bool ILI9341::updateFrame(){
        if(_hasBackFrame == false){
            return false;
        }

        if(_isUpdatedRecently == true){
            return false;
        }
        
        _selectedFrameBuffer = !_selectedFrameBuffer;

        setLayer(0, _FrameBuffer[_selectedFrameBuffer]);

        _FrameBuffer[!_selectedFrameBuffer].copyBuffer(_FrameBuffer[_selectedFrameBuffer],config.hdma2d);
        _isUpdatedRecently = true;

        return true;
    }
}
