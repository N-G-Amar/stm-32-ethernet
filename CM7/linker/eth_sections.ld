/* ETH DMA sections for STM32H747 CM7. Paste inside SECTIONS {} after .bss. */
.eth_dma (NOLOAD) :
{
  . = ABSOLUTE(0x30040000);
  _eth_desc_start = .;
  *(.RxDecripSection)
  *(.TxDecripSection)
  _eth_desc_end = .;
  . = ABSOLUTE(0x30040100);
  _eth_rxpool_start = .;
  *(.Rx_PoolSection)
  _eth_rxpool_end = .;
} >RAM_D2
ASSERT(_eth_desc_end <= 0x30040100, "ETH descriptors exceed 256 B")
ASSERT(_eth_rxpool_end <= 0x30048000, "ETH RX pool exceeds D2 SRAM3")
