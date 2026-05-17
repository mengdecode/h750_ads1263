#ifndef __AD56X7_H
#define __AD56X7_H 

#ifdef __cplusplus
 extern "C" {
#endif 
#include <rtthread.h>
#include <rtdevice.h>
#include "stdbool.h"


//**************声明常量和结构定义--开始****************************
typedef struct st_ad5627r	*st_ad5627r_t;

struct st_ad5627r_cfg				//配置
{
	const char 	*ad5627r_i2c_bus_name;					
	uint8_t     ad5627r_addr;
	bool        internal_ref_enable;      
};
typedef struct st_ad5627r_cfg *st_ad5627r_cfg_t;


struct st_ad5627r_sta				//状态数据
{
	uint16_t   CHA_data;
	uint16_t   CHB_data;

};
typedef struct st_ad5627r_sta *st_ad5627r_sta_t;

struct st_ad5627r_ops				//函数
{
	rt_err_t (*write)(st_ad5627r_t ad5627r, rt_uint8_t reg, rt_uint16_t data);
};

struct st_ad5627r	
{	
	struct st_ad5627r_cfg cfg;
	struct st_ad5627r_sta sta;
	struct rt_i2c_bus_device *i2c_dev;
	const struct st_ad5627r_ops *ops;
};



uint32_t  rt_ad5627r_init(st_ad5627r_t ad5627 ,st_ad5627r_cfg_t cfg);
//**************声明常量和结构定义--结束****************************

///************声明为其他C文件使用的外部变量--开始********

//************声明为其他C文件使用的外部变量--结束********

//************声明为其他C文件使用的外部函数--开始********

void AD5627R_CHAOut(st_ad5627r_t dev_ad5627r ,rt_uint16_t Data);
void AD5627R_CHBOut(st_ad5627r_t dev_ad5627r ,rt_uint16_t Data);

//************声明为其他C文件使用的外部函数--结束********
#ifdef __cplusplus
}
#endif


#endif
