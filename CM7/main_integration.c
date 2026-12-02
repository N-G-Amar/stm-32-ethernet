#include "eth_mpu.h"
#include "net_app.h"
#include "amr_link.h"
int main(void){
  eth_mpu_config();
  /* CubeMX: MPU_Config(); caches; dual-core boot sync; HAL_Init(); SystemClock_Config(); */
  eth_d2sram_clk_enable();
  /* CubeMX: MX_GPIO_Init(); MX_USARTx_Init(); MX_ETH_Init(); */
  net_app_init();
  while(1){net_app_process();}
}
void amr_on_cmd_vel(float v,float w){(void)v;(void)w;}
void amr_on_comm_timeout(void){}
void amr_on_estop(uint8_t e){(void)e;}
void amr_on_client(uint8_t c){(void)c;}
