#include "FrameBuffer.hpp"
#include "font/fonts.hpp"
#include "main.h"
#include <cstdint>
#include <cstring>


namespace TFT_LCD {
    Pixel::Pixel(uint8_t red, uint8_t green, uint8_t blue)
        : value{
            static_cast<uint16_t>((0x1F & blue) | ((0x3F & green) << 5) | ((0x1F & red) << 11))
        }
    { }


    FrameBuffer::FrameBuffer(uint16_t* const buffer, uint32_t width, uint32_t height)
        : _buffer{reinterpret_cast<Pixel*>(buffer)}, _width{width}, _height{height}
    { }

    void FrameBuffer::setBuffer(Pixel* const newBuffer){
        _buffer = newBuffer;
    }

    uint32_t FrameBuffer::getWidth() const {
        return _width;
    }

    void FrameBuffer::setWidth(uint32_t width){
        _width = width;
    }

    uint32_t FrameBuffer::getHeight() const {
        return _height;
    }

    void FrameBuffer::copyBuffer(FrameBuffer& other,DMA2D_HandleTypeDef * hdma2d){

        if(hdma2d == nullptr){
            memcpy(getBufferAddress(), other.getBufferAddress(),
                    _height*_width* sizeof(Pixel));
        }
        else{
                HAL_DMA2D_Start(
                        hdma2d,
                        (uint32_t)other.getBufferAddress(),   // Source
                        (uint32_t)this->getBufferAddress(),  // Destination (LTDC가 읽음)
                        _width,
                        _height);

                HAL_DMA2D_PollForTransfer(hdma2d, HAL_MAX_DELAY);
        }
    }

    void FrameBuffer::setHeight(uint32_t height){
        _height = height;
    }

    Pixel* FrameBuffer::operator[](uint32_t y){
        return &_buffer[y * _width];
    }

    const Pixel* FrameBuffer::operator[](uint32_t y) const{
        return &_buffer[y * _width];
    }

    bool FrameBuffer::setPixel(uint32_t x, uint32_t y, Pixel color){
        if(x >= _width || y >= _height) return false;

        (*this)[y][x] = color;
        return true;
    }

    void FrameBuffer::drawRectangle(uint32_t x, uint32_t y, uint32_t width, uint32_t height, Pixel color){
        for(uint32_t iy = 0; iy < height; iy++){
            for(uint32_t ix = 0; ix < width; ix++){
                setPixel(x + ix, y + iy, color);
            }
        }
    }

    void FrameBuffer::clear(){
        drawRectangle(0, 0, _width, _height, Pixel(0,0,0));
    }

    void FrameBuffer::putText(std::string text,uint32_t x,uint32_t y,const sFONT& font,Pixel color){
        for(size_t idx = 0; idx < text.size();idx++){
            putChar(text[idx] ,x + (idx * font.Width) ,y ,font,color);
        }
    }

    void FrameBuffer::putChar(uint8_t character,uint32_t x,uint32_t y,const sFONT& font,Pixel color){
        const size_t widthBytes = ((font.Width - 1) / 8) + 1;
        const size_t charBytes = widthBytes * font.Height;

        const uint8_t * const charAddress = &font.table[charBytes * (character - ' ')];

        constexpr uint32_t BYTE_BIT_COUNT = 8;
        
        for(uint32_t idx = 0;idx < charBytes;idx++){
            for(uint32_t bitIdx = 0; bitIdx < BYTE_BIT_COUNT;bitIdx++){
                bool curBit = (0x80 >> bitIdx) & charAddress[idx];

                if(curBit == true){
                    size_t pixelX = (((idx % widthBytes) * 8) + bitIdx);
                    
                    if(setPixel(x + pixelX, y + (idx / widthBytes), color) == false){
                        break;
                    }
                }
            }
        }
    }
}
