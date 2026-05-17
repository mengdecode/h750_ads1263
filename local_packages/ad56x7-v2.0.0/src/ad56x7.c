/********************************************
锟斤拷锟斤拷芯片锟斤拷STM32 Controller
AD5627R锟斤拷锟斤拷

********************************************/

#include "AD56x7.h"

////******************声明内部全局变量，只在本文件内使用--开始*****************
#define	DAC_A	  0
#define	DAC_B	  1
#define	DAC_ALL	7
#define	DAC_CMD_UPDATE	0X03
#define	DAC_CMD_RESET	0X05
#define	DAC_CMD_REF		0X07
#define	REF_ENABLE		0x01

////******************声明内部全局变量，只在本文件内使用--结束******************

////******************声明内部函数，只在本文件内使用--开始**********************


////******************声明内部函数，只在本文件内使用--结束**********************

////******************声明为其它C文件使用的外部变量--开始**********************

////******************声明为其它C文件使用的外部变量--结束**********************


////******************声明为其它C文件使用的外部函数--开始***********************

////******************声明为其它C文件使用的外部函数--结束***********************

//DAC write function 
//DacNum: 0X00---DAC A; 0X01---DAC B; 0X07--- both DACs
//Cmd	: 	  
//		0x03 -- Write and update DAC 
//		0x05 -- Reset
//		0x07 -- Internal Reference setup(on/off)		

/* AD5627 通道A输出 前12位有效*/  
void AD5627R_CHAOut(st_ad5627r_t dev_ad5627r , uint16_t Data)
{
	 
	 rt_uint8_t cmd;
		  /* 查找I2C总线设备，获取I2C总线设备句柄 */
    dev_ad5627r->i2c_dev = (struct rt_i2c_bus_device *)rt_device_find(dev_ad5627r->cfg.ad5627r_i2c_bus_name);

    if (dev_ad5627r->i2c_dev == RT_NULL)
    {
        rt_kprintf("can't find %s device!\n", dev_ad5627r->cfg.ad5627r_i2c_bus_name);
    }
    else
    {
       cmd = 0x00 + (DAC_CMD_UPDATE<<3) + DAC_A;
			
			dev_ad5627r->ops->write(dev_ad5627r,cmd,Data);

    }
}

/* AD5627 通道B输出 前12位有效*/  
void AD5627R_CHBOut(st_ad5627r_t dev_ad5627r ,uint16_t Data)
{

	 rt_uint8_t cmd;
	     /* 查找I2C总线设备，获取I2C总线设备句柄 */
    dev_ad5627r->i2c_dev = (struct rt_i2c_bus_device *)rt_device_find(dev_ad5627r->cfg.ad5627r_i2c_bus_name);

    if (dev_ad5627r->i2c_dev == RT_NULL)
    {
        rt_kprintf("can't find %s device!\n", dev_ad5627r->cfg.ad5627r_i2c_bus_name);
    }
    else
    {
        cmd = 0x00 + (DAC_CMD_UPDATE<<3) + DAC_B;
				dev_ad5627r->ops->write(dev_ad5627r,cmd,Data);
      
    }
}


/* 写AD5627寄存器 */
static rt_err_t ad5627r_write(st_ad5627r_t dev_ad5627r,rt_uint8_t reg, rt_uint16_t data)
{
		
	  rt_uint8_t buf[3];
    struct rt_i2c_msg msgs;

	    /* 查找I2C总线设备，获取I2C总线设备句柄 */
    dev_ad5627r->i2c_dev = (struct rt_i2c_bus_device *)rt_device_find(dev_ad5627r->cfg.ad5627r_i2c_bus_name);
	
    buf[0] = reg; //cmd
    buf[1] = (data>>8)&0xff;
    buf[2] = data&0xff;

	
    msgs.addr = dev_ad5627r->cfg.ad5627r_addr;
    msgs.flags = RT_I2C_WR;
    msgs.buf = buf;
    msgs.len = 3;

     /* 调用I2C设备接口传输数据 */
     if (rt_i2c_transfer(dev_ad5627r->i2c_dev, &msgs, 1) == 1)
    {
        return RT_EOK;
    }
    else
    {
        return -RT_ERROR;
    }
	
}

//函数初始化结构
const struct st_ad5627r_ops ad5627r_ops=
{
	.write = ad5627r_write,
};


uint32_t  rt_ad5627r_init(st_ad5627r_t dev_ad5627r ,st_ad5627r_cfg_t cfg)
{
	dev_ad5627r->cfg = *cfg;
	dev_ad5627r->ops = &ad5627r_ops;
	
		rt_uint8_t cmd;
    /* 查找I2C总线设备，获取I2C总线设备句柄 */
    dev_ad5627r->i2c_dev = (struct rt_i2c_bus_device *)rt_device_find(dev_ad5627r->cfg.ad5627r_i2c_bus_name);

    if (dev_ad5627r->i2c_dev == RT_NULL)
    {
        rt_kprintf("can't find %s device!\n", dev_ad5627r->cfg.ad5627r_i2c_bus_name);
    }
    else
    {
        cmd = 0x00 + (DAC_CMD_REF<<3) + DAC_ALL;

				dev_ad5627r->ops->write(dev_ad5627r,cmd,dev_ad5627r->cfg.internal_ref_enable);

        rt_thread_mdelay(100);
			
        cmd =0x00 + (DAC_CMD_UPDATE<<3) + DAC_ALL;

				dev_ad5627r->ops->write(dev_ad5627r,cmd,0);
			
        rt_thread_mdelay(100);
      
    }
		rt_kprintf(" The device %s initialization completed !\n", dev_ad5627r->cfg.ad5627r_i2c_bus_name);
	return RT_EOK;
}


