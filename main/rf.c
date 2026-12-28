#include "rf.h"
#include "board.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
static spi_device_handle_t dev;
static esp_err_t reg_io(uint8_t cmd,uint8_t value,uint8_t *out){
 if(!dev)return ESP_ERR_INVALID_STATE;
 uint8_t tx[2]={cmd,value},rx[2]={0};
 spi_transaction_t t={.length=16,.tx_buffer=tx,.rx_buffer=rx};
 esp_err_t e=spi_device_transmit(dev,&t);
 if(e==ESP_OK && out)*out=rx[1];
 return e;
}
esp_err_t monitor_nrf_init(void){
 const char *tag="nrf_probe";
 const char *stage="gpio";
 bool bus_ready=false;
 gpio_config_t g={.pin_bit_mask=1ULL<<PIN_RF_CE,.mode=GPIO_MODE_OUTPUT};
 esp_err_t e=gpio_config(&g);if(e!=ESP_OK)goto failed;
 gpio_set_level(PIN_RF_CE,0);
 spi_bus_config_t bus={.mosi_io_num=PIN_MOSI,.miso_io_num=PIN_MISO,.sclk_io_num=PIN_SCK,.quadwp_io_num=-1,.quadhd_io_num=-1};
 stage="spi_bus_initialize";
 e=spi_bus_initialize(SPI3_HOST,&bus,SPI_DMA_DISABLED);if(e!=ESP_OK)goto failed;
 bus_ready=true;
 spi_device_interface_config_t cfg={.clock_speed_hz=1000000,.mode=0,.spics_io_num=PIN_RF_CSN,.queue_size=1};
 stage="spi_bus_add_device";
 e=spi_bus_add_device(SPI3_HOST,&cfg,&dev);if(e!=ESP_OK)goto failed;
 uint8_t old=0,v=0;
 stage="read_rf_ch";
 e=reg_io(0x05,0,&old);if(e!=ESP_OK)goto failed;
 stage="write_rf_ch";
 e=reg_io(0x25,42,NULL);if(e!=ESP_OK)goto failed;
 stage="verify_rf_ch";
 e=reg_io(0x05,0,&v);if(e!=ESP_OK)goto failed;
 if(v!=42){
  ESP_LOGW(tag,"RF_CH readback mismatch: before=0x%02x after=0x%02x expected=0x2a",old,v);
  e=ESP_ERR_NOT_FOUND;goto failed;
 }
 stage="configure_rx";
 e=reg_io(0x21,0,NULL);if(e!=ESP_OK)goto failed;
 e=reg_io(0x22,0,NULL);if(e!=ESP_OK)goto failed;
 e=reg_io(0x20,0x0f,NULL);if(e!=ESP_OK)goto failed;
 esp_rom_delay_us(2000);
 ESP_LOGI(tag,"SPI register readback verified");
 return ESP_OK;
failed:
 ESP_LOGW(tag,"Initialization failed at %s: %s",stage,esp_err_to_name(e));
 if(dev){spi_bus_remove_device(dev);dev=NULL;}
 if(bus_ready)spi_bus_free(SPI3_HOST);
 return e;
}

esp_err_t monitor_nrf_sample(uint8_t channel,bool *detected){
 if(!detected||channel>83)return ESP_ERR_INVALID_ARG;
 esp_err_t setup=reg_io(0x21,0,NULL);if(setup!=ESP_OK)return setup;
 gpio_set_level(PIN_RF_CE,0);
 esp_err_t e=reg_io(0x25,channel,NULL);if(e!=ESP_OK)return e;
 gpio_set_level(PIN_RF_CE,1);
 esp_rom_delay_us(180);
 gpio_set_level(PIN_RF_CE,0);
 uint8_t v=0;e=reg_io(0x09,0,&v);
 if(e==ESP_OK)*detected=(v&1)!=0;
 return e;
}
/* Fixed-size application packet. The address identifies our test network;
   it provides no cryptographic authentication. */
static const uint8_t peer[5]={'M','O','N','0','1'};
static uint16_t sequence;
static esp_err_t bytes_io(uint8_t command,const uint8_t *tx,uint8_t *rx,size_t size){
 if(!dev || size>32)return ESP_ERR_INVALID_ARG;
 uint8_t out[33]={command},in[33]={0};
 if(tx)memcpy(out+1,tx,size);
 spi_transaction_t t={.length=(size+1)*8,.tx_buffer=out,.rx_buffer=in};
 esp_err_t e=spi_device_transmit(dev,&t);
 if(e==ESP_OK && rx)memcpy(rx,in+1,size);
 return e;
}
static esp_err_t packet_config(bool receive){
 gpio_set_level(PIN_RF_CE,0);
 esp_err_t e;
 #define WR(reg,val) do { e=reg_io(0x20|(reg),(val),NULL); if(e!=ESP_OK)return e; } while(0)
 WR(0x05,40); WR(0x01,1); WR(0x02,1); WR(0x03,3);
 WR(0x04,0x2f); WR(0x11,32); WR(0x1c,0); WR(0x1d,0);
 e=bytes_io(0x2a,peer,NULL,5);if(e!=ESP_OK)return e;
 e=bytes_io(0x30,peer,NULL,5);if(e!=ESP_OK)return e;
 WR(0x00,receive?0x0f:0x0e);
 #undef WR
 return ESP_OK;
}
esp_err_t monitor_nrf_receive(bool *received){
 if(!received)return ESP_ERR_INVALID_ARG;
 *received=false;
 esp_err_t e=packet_config(true);if(e!=ESP_OK)return e;
 esp_rom_delay_us(150);gpio_set_level(PIN_RF_CE,1);
 vTaskDelay(pdMS_TO_TICKS(40));gpio_set_level(PIN_RF_CE,0);
 uint8_t status=0;
 e=reg_io(0x17,0,&status);if(e!=ESP_OK)return e;
 if(!(status&1)){
  uint8_t packet[32];
  e=bytes_io(0x61,NULL,packet,sizeof(packet));if(e!=ESP_OK)return e;
  *received=memcmp(packet,"MON1",4)==0 && packet[6]==4 && memcmp(packet+7,"TEST",4)==0;
  e=reg_io(0x27,0x40,NULL);if(e!=ESP_OK)return e;
 }
 return ESP_OK;
}
esp_err_t monitor_nrf_send_test(void){
 esp_err_t e=packet_config(false);if(e!=ESP_OK)return e;
 uint8_t packet[32]={0};memcpy(packet,"MON1",4);
 sequence++;packet[4]=sequence>>8;packet[5]=sequence;packet[6]=4;memcpy(packet+7,"TEST",4);
 e=reg_io(0x27,0x30,NULL);if(e!=ESP_OK)return e;
 e=bytes_io(0xa0,packet,NULL,sizeof(packet));if(e!=ESP_OK)return e;
 esp_rom_delay_us(150);gpio_set_level(PIN_RF_CE,1);esp_rom_delay_us(15);gpio_set_level(PIN_RF_CE,0);
 for(unsigned i=0;i<30;i++){
  uint8_t status=0;e=reg_io(0x07,0,&status);if(e!=ESP_OK)return e;
  if(status&0x20){reg_io(0x27,0x20,NULL);return ESP_OK;}
  if(status&0x10){reg_io(0x27,0x10,NULL);bytes_io(0xe1,NULL,NULL,0);return ESP_FAIL;}
  vTaskDelay(pdMS_TO_TICKS(1));
 }
 bytes_io(0xe1,NULL,NULL,0);return ESP_ERR_TIMEOUT;
}
