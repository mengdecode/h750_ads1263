/********************************************

********************************************/

#include "AD56x7.h"


//#define AD5627R_I2C_BUS_NAME          "i2c2"  
//#define AD5627R_ADDR                   0x0C   

//struct st_ad5627r	GF_AD5627R;


//static int ad5627r_example()
//{
//	struct st_ad5627r_cfg cfg;
//	
//	cfg.ad5627r_i2c_bus_name = AD5627R_I2C_BUS_NAME;
//	cfg.ad5627r_addr = AD5627R_ADDR;
//	cfg.internal_ref_enable = RT_TRUE;
//	
//	rt_ad5627r_init(&GF_AD5627R,&cfg);
//	
//	return RT_EOK;
//}

//INIT_DEVICE_EXPORT(ad5627r_example);

//static void ad5627r_DAout_example(uint8_t argc, char **argv) 
//{
//	 char *value = NULL;
//	 value = argv[1];
//	 float	fv = atof(value);
//	 uint16_t outdata = fv * 0x0fff / 5;
//	
//   AD5627R_CHAOut(&GF_AD5627R,outdata << 4);
//	 AD5627R_CHBOut(&GF_AD5627R,outdata << 4);
//   
//    if (argc) {
//        rt_kprintf("The %s value is %d.\n",argv[1],outdata);
//    } else {
//        rt_kprintf("Can't find %s.\n");
//    }
//}
//MSH_CMD_EXPORT(ad5627r_DAout_example,enter);

