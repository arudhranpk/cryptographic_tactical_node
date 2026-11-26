################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (14.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/Src/Drivers/E32_900T20D/E32_900T20D.c 

OBJS += \
./Core/Src/Drivers/E32_900T20D/E32_900T20D.o 

C_DEPS += \
./Core/Src/Drivers/E32_900T20D/E32_900T20D.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Src/Drivers/E32_900T20D/%.o Core/Src/Drivers/E32_900T20D/%.su Core/Src/Drivers/E32_900T20D/%.cyclo: ../Core/Src/Drivers/E32_900T20D/%.c Core/Src/Drivers/E32_900T20D/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F411xE -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Core-2f-Src-2f-Drivers-2f-E32_900T20D

clean-Core-2f-Src-2f-Drivers-2f-E32_900T20D:
	-$(RM) ./Core/Src/Drivers/E32_900T20D/E32_900T20D.cyclo ./Core/Src/Drivers/E32_900T20D/E32_900T20D.d ./Core/Src/Drivers/E32_900T20D/E32_900T20D.o ./Core/Src/Drivers/E32_900T20D/E32_900T20D.su

.PHONY: clean-Core-2f-Src-2f-Drivers-2f-E32_900T20D

