#include <stdbool.h>
#include <stdint.h>
#include <string.h> 
#include "main.h"
#include "tim.h"
#include "gpio.h"
#include "ls013b7dh03.h"
#include "oled_font.h"
#include "spi.h"
#include "User_Hardware.h"
static void delay_us(uint32_t us)
{
//    uint32_t count = (SystemCoreClock / 1000000) * us / 5; // ??????
//    while(count--) __NOP();
}
#define delay_us(x) delay_us(x)
#define delay_ms(x) HAL_Delay(x)


// Commands
#define MLCD_WR 0x80 //MLCD write line command
#define MLCD_CM 0x20 //MLCD clear memory command
#define MLCD_NO 0x00 //MLCD NOP command (used to switch VCOM)

//defines the VCOM bit in the command word that goes to the LCD
#define VCOM_HI 0x40
#define VCOM_LO 0x00


#define DIS_1 HAL_GPIO_WritePin(LCD_DIS_Port, LCD_DIS_Pin, GPIO_PIN_SET);
#define DIS_0 HAL_GPIO_WritePin(LCD_DIS_Port, LCD_DIS_Pin, GPIO_PIN_RESET);

#define SCS_1 HAL_GPIO_WritePin(LCD_CS_Port, LCD_CS_Pin, GPIO_PIN_SET);
#define SCS_0 HAL_GPIO_WritePin(LCD_CS_Port, LCD_CS_Pin, GPIO_PIN_RESET);


char LCD_GRAM[LINE][LINE_SIZE];

void lcd_init(void)
{
		DIS_0;
		SCS_0;
		lcd_clear();
		DIS_1;
		delay_us(3);
		delay_us(3);
}


// 纯净的 SPI 发送函数 (不带 Init，极快)
static void lcd_spi_send(uint8_t data)
{
    HAL_SPI_Transmit(&hspi1, &data, 1, 10);
}

void write_byte(uint8_t Dbyte)
{
	hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
	HAL_SPI_Init(&hspi1); 
    HAL_SPI_Transmit(&hspi1, &Dbyte, 1, HAL_MAX_DELAY);
}


uint8_t reverse_bits(uint8_t b)
{
    b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
    b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
    b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
    return b;
}

void write_byte1(uint8_t Dbyte)
{
	hspi1.Init.FirstBit = SPI_FIRSTBIT_LSB;
	HAL_SPI_Init(&hspi1); 
    HAL_SPI_Transmit(&hspi1, &Dbyte, 1, HAL_MAX_DELAY);
	
}
void lcd_clear(void)
{
	SCS_1;
	delay_us(1);
	write_byte(0x20);
	write_byte(0);
	delay_us(1);
	SCS_0;
}
void lcd_refresh(void)
{
    uint8_t i = 0, ln = 0;
    uint8_t cmd = 0x80; // Write Line Command
    uint8_t dummy = 0x00;

    // 1. 【关键优化】只在开始时检查并设置一次 MSB 模式
    // 以后循环里再也不用调用 HAL_SPI_Init 了
    if (hspi1.Init.FirstBit != SPI_FIRSTBIT_MSB) 
    {
        hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
        HAL_SPI_Init(&hspi1);
    }

    SCS_1; // 拉高片选
    delay_us(2);

    // 2. 发送命令
    lcd_spi_send(cmd);

    // 3. 循环发送每一行
    for(ln = 0; ln < 128; ln++)
    {
        // --- 行号处理 ---
        // 原本代码：write_byte1(127 - ln); (硬件 LSB 模式)
        // 现在代码：利用 reverse_bits 软反转，配合 MSB 模式发送
        // 效果等同于 LSB 发送，但不需要切换 SPI 模式，速度快得多
        lcd_spi_send(reverse_bits(127 - ln));

        // --- 数据处理 ---
        for(i = 0; i < 16; i++)
        {
            // 获取数据 (保留你原本的旋转逻辑：从后往前取)
            uint8_t dat = (uint8_t)LCD_GRAM[ln][15 - i];
            
            // 原本代码：write_byte(reverse_bits(dat)); 
            // write_byte 本身就是 MSB 模式，所以这里逻辑保持完全一致
            lcd_spi_send(reverse_bits(dat)); 
        }

        // 行尾 Dummy 字节
        lcd_spi_send(dummy);
    }

    // 4. 帧尾 Dummy 字节
    lcd_spi_send(dummy);
    lcd_spi_send(dummy);

    delay_us(2);
    SCS_0; // 拉低片选
}

void lcd_drawpoint(uint16_t x,uint16_t y,bool bDraw){
	
 uint16_t pos,bx,tmp;

  if(x>OLED_MAX_X-1||y>OLED_MAX_Y-1)
    return;
  pos=15-y/8;
  bx=y%8;
	tmp=1<<(bx);
  if(bDraw)
     LCD_GRAM[x][pos]|= tmp;
    else
     LCD_GRAM[x][pos]&= ~tmp; 
    
}

void lcd_fillRect(uint16_t x,uint16_t y,uint16_t w,uint16_t h,bool bDraw)
{
  uint16_t wi,hi;
  for(hi=0;hi<h;hi++){
   for(wi=0;wi<w;wi++)
      lcd_drawpoint(x+wi,y+hi,bDraw);
  }
}

void lcd_fillRectByXY(uint16_t x0,uint16_t y0,uint16_t x1,uint16_t y1,bool bDraw)
{
   uint16_t xStart=0,yStart=0;
   uint16_t w,h;
   
   if(x0<x1){
     xStart=x0;
     w=x1-x0+1;
   }else{
     xStart=x1;
     w=x0-x1+1;
   }
   
   if(y0<y1){
     yStart=y0;
     h=y1-y0+1;
   }else{
      yStart=y1;
      h=y0-y1+1;
   }
   lcd_fillRect(xStart,yStart,w,h,bDraw);
   
}

uint32_t lcd_getpoint(uint16_t x,uint16_t y)
{
}
void lcd_print_char(uint8_t x,uint8_t y,uint8_t chr,uint8_t size,uint8_t mode)
{                   
    uint8_t temp,t,t1;
    uint8_t y0=y;
    uint8_t csize=(size/8+((size%8)?1:0))*(size/2);      
    chr=chr-' ';       
    for(t=0;t<csize;t++)
    {   
        if(size==12)temp=asc2_1206[chr][t];         
        else if(size==16)temp=asc2_1608[chr][t];    
        else if(size==24)temp=asc2_2412[chr][t];    
        else return;                                
        for(t1=0;t1<8;t1++)
        {
            if(temp&0x80)lcd_drawpoint(x,y,!mode);
            else lcd_drawpoint(x,y,mode);
            temp<<=1;
            y++;
            if((y-y0)==size)
            {
                y=y0;
                x++;
                break;
            }
        }    
    }          
}

uint32_t mypow(uint8_t m,uint8_t n)
{
    uint32_t result=1;    
    while(n--)result*=m;    
    return result;
}                 
         
void lcd_print_num(uint8_t x,uint8_t y,uint32_t num,uint8_t len,uint8_t size)
{           
    uint8_t t,temp;
    uint8_t enshow=0;                           
    for(t=0;t<len;t++)
    {
        temp=(num/mypow(10,len-t-1))%10;
        if(enshow==0&&t<(len-1))
        {
            if(temp==0)
            {
                lcd_print_char(x+(size/2)*t,y,' ',size,0);
                continue;
            }else enshow=1; 
              
        }
        lcd_print_char(x+(size/2)*t,y,temp+'0',size,0); 
    }
} 

void lcd_print_string(uint8_t x,uint8_t y,const uint8_t *p,uint8_t size)
{   
    while((*p<='~')&&(*p>=' '))
    {       
        if(x>(128-(size/2))){x=0;y+=size;}
        if(y>(128-size)){y=x=0;lcd_clear();}
        lcd_print_char(x,y,*p,size,1);    
        x+=size/2;
        p++;
    }  
     
}
