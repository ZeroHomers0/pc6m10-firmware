"""双项目软件A/B公共支持。所有地址按各项目原BIN分别登记。

EEPROM模型在字节收发边界提供外部器件响应；寄存器封装、参数加载/同步、
通信分发实际执行。仅跳过已验证的纯空转延时，按其units推进逻辑时间。
不以本模型代替GPIO位收发测试。
"""
import sys
import struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools/verification'))
IS12=(ROOT/'pc12m2_orig.bin').exists()
V=__import__('verify_firmware_equivalence_12' if IS12 else 'verify_firmware_equivalence')
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_PC,UC_ARM_REG_LR

OLD6={'parameters_load_config':0x25dc,'parameters_sync_to_eeprom':0x35f2,'i2c_write_reg':0x1e88,'i2c_read_reg':0x1ebc,
      'i2c_start':0x1cae,'i2c_stop':0x1cfe,'i2c_write_byte':0x1d3c,'i2c_read_byte':0x1dfa,'i2c_delay':0x1c82,
      'i2c_delay_short':0x1c6c,'modbus_process_frame':0xb642,'uart3_tx_byte':0xae0c,'output_stage':0xe9ac,
      'UART3_IRQHandler':0xaf08,'uart3_rx_timeout_monitor':0xae50,'TIMER0_IRQHandler':0x29a,
      'adc0_wait_done':0x1fa6,'adc0_scan_channels':0x1fbc,'ui_state_machine_process':0x458c}
OLD12={'parameters_load_config':0x258c,'parameters_sync_to_eeprom':0x3534,'i2c_write_reg':0x1e38,'i2c_read_reg':0x1e6c,
       'i2c_start':0x1c5e,'i2c_stop':0x1cae,'i2c_write_byte':0x1cec,'i2c_read_byte':0x1daa,'i2c_delay':0x1c32,
       'i2c_delay_short':0x1c1c,'modbus_process_frame':0xb3b2,'uart3_tx_byte':0xab7c,'output_stage':0xe70c,
       'UART3_IRQHandler':0xac78,'uart3_rx_timeout_monitor':0xabc0,'TIMER0_IRQHandler':0x29a,
       'adc0_wait_done':0x1f56,'adc0_scan_channels':0x1f6c,'ui_state_machine_process':0x4464}
OLD_TO_NEW_FUNCTIONS={ "wdt_init": "watchdog_init", "wd_feed": "watchdog_feed", "long_delay": "delay_startup_settle", "Delay": "delay_busy_loops", "lcd_ctrl_line": "lcd_backlight_set", "lcd_data_byte": "lcd_write_data_byte", "gpio1_init": "lcd_gpio_init", "disp_data": "display_write_data", "disp_cmd": "display_write_command", "disp_clear": "display_clear", "disp_render_char8": "display_draw_char8", "disp_render_char16": "display_draw_char16", "disp_string": "display_draw_string", "disp_digit": "display_draw_digit", "disp_number3": "display_draw_number3", "disp_uint4": "display_draw_uint4", "disp_uint5": "display_draw_uint5", "disp_number": "display_draw_uint6", "disp_signed_angle": "display_draw_signed_angle", "disp_offset": "display_draw_offset", "disp_uint2": "display_draw_uint2", "disp_fixed_1dec": "display_draw_fixed_1dec", "disp_decimal1": "display_draw_decimal1", "disp_splash_screen": "display_show_main_screen", "disp_screen_static": "display_show_static_screen", "disp_screen_calib": "display_show_calibration_screen", "gpio_inputs_dir_init": "input_gpio_init", "gpio0_input_init": "input_gpio0_init", "read_input_p02": "input_read_p02", "input_scan_state": "input_scan", "scan_run_stop": "input_scan_run_stop", "debounce_p09": "input_debounce_p09", "debounce_p116": "input_debounce_p116", "debounce_p117": "input_debounce_p117", "debounce_p06": "input_debounce_p06", "chk_p02_p03": "input_check_interlock", "freq_adjust_sync": "frequency_adjust_process", "load_config": "parameters_load_config", "param_sync_live_to_eeprom": "parameters_sync_to_eeprom", "state_machine": "ui_state_machine_process", "modbus_dispatch": "modbus_process_frame", "modbus_read_reg": "modbus_read_register", "modbus_write_multi": "modbus_write_registers", "crc16": "crc16_compute", "pin_config": "board_pins_configure", "gpio_outputs_set": "board_outputs_set_safe", "fio1_pin22_ctrl": "bsp_gpio_p1_22_set", "fio0_pin22_ctrl": "bsp_gpio_p0_22_set", "fio1_pin20_ctrl": "bsp_gpio_p1_20_set", "fio1_pin21_ctrl": "bsp_gpio_p1_21_set", "fio1_pin23_ctrl": "bsp_gpio_p1_23_set", "out_relay_p020": "bsp_gpio_p0_20_set", "out_relay_p021": "bsp_gpio_p0_21_set", "run_stop_preset": "output_run_stop_preset", "closed_loop_integral": "closed_loop_compute_pid", "closed_loop_wrapper": "closed_loop_compute_throttled", "strpool_map": "ui_string_resolve" }
OLD=OLD12 if IS12 else OLD6
def address(new,name): return V.SYMS[name] if new else OLD[name]
def word(u,a,v): u.mem_write(a,struct.pack('<I',v&0xffffffff))
def readword(u,a): return struct.unpack('<I',u.mem_read(a,4))[0]
def call(u,new,name,args=(),budget=2000000):
    for r,val in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args): u.reg_write(r,val&0xffffffff)
    u.reg_write(UC_ARM_REG_LR,0x3ff01)
    V.run(u,address(new,name),max_insn=budget)
    return u.reg_read(UC_ARM_REG_R0)
def crc(data):
    v=0xffff
    for b in data:
        v^=b
        for _ in range(8):v=(v>>1)^0xa001 if v&1 else v>>1
    return v
def frame(data): return bytes(data)+struct.pack('<H',crc(data))
def parameters(u):return bytes(u.mem_read(0x10001620,0x110))

class PowerCut(RuntimeError):
    """测试事件：在两个字节事务之间断电，不能归类为正常返回。"""

class Eeprom:
    """256字节持久介质；写忙5个逻辑units；NACK不提交事务。

    nack_at为每个START后第几个发送字节返回NACK，None为无故障。
    被拒绝后的后续字节依旧能被固件发送，整笔事务不生效。
    """
    def __init__(self,image=None,nack_at=None):
        self.image=bytearray(image if image is not None else b'\xff'*256)
        self.nack_at=nack_at; self.now=0; self.busy_until=0; self.events=[]
        self.segment=[]; self.acknowledged=True; self.cursor=0; self.started=False
        self.cut_after=None;self.commits=0
    def attach(self,u,new):
        names=('i2c_start','i2c_stop','i2c_write_byte','i2c_read_byte','i2c_delay','i2c_delay_short')
        table={address(new,n):n for n in names}
        def hook(m,a,n,unused):
            name=table.get(a)
            if name is None:return
            if name=='i2c_start':
                if len(self.segment)>=2 and self.segment[0]==0xa6:self.cursor=self.segment[1]
                self.segment=[];self.acknowledged=True;self.started=True
                self.events.append(('start',))
                return  # START/STOP GPIO本体仍执行
            if name=='i2c_stop':
                self.events.append(('stop',))
                if len(self.segment)==3 and self.segment[0]==0xa6 and self.acknowledged:
                    if self.cut_after is not None and self.commits>=self.cut_after:raise PowerCut('介质提交边界断电')
                    _,reg,val=self.segment; self.image[reg]=val;self.busy_until=self.now+5
                    self.commits+=1
                    self.events.append(('commit',reg,val))
                self.segment=[];self.started=False
                return
            if name=='i2c_write_byte':
                val=m.reg_read(UC_ARM_REG_R0)&255
                index=len(self.segment)
                nack=self.now<self.busy_until or index==self.nack_at or (index==0 and val not in (0xa6,0xa7))
                self.segment.append(val);self.acknowledged &= not nack
                self.events.append(('tx',val,int(nack)))
                m.reg_write(UC_ARM_REG_R0,int(nack))
            elif name=='i2c_read_byte':
                val=self.image[self.cursor] if self.segment==[0xa7] and self.acknowledged else 255
                self.events.append(('rx',self.cursor,val));m.reg_write(UC_ARM_REG_R0,val)
            elif name=='i2c_delay':
                units=m.reg_read(UC_ARM_REG_R0)
                self.events.append(('wait',units));self.now+=units
            m.reg_write(UC_ARM_REG_PC,m.reg_read(UC_ARM_REG_LR))
        u.hook_add(UC_HOOK_CODE,hook)
        return self

def setup(new,store):
    u=V.machine(new);store.attach(u,new)
    return u

def dispatch(u,new,wire):
    state,length,slave,txbuf=(0x10001770,0x10001772,0x100016f7,0x10002340) if IS12 else (0x10001790,0x10001792,0x100016ff,0x1000236c)
    u.mem_write(0x10002278 if IS12 else 0x100022a4,wire);u.mem_write(state,b'\x05');u.mem_write(length,bytes((len(wire),)));u.mem_write(slave,b'\x01')
    sent=[]
    def tx(m,a,n,user):
        sent.append(bytes(m.mem_read(txbuf,m.reg_read(UC_ARM_REG_R0)&255)))
        m.reg_write(UC_ARM_REG_PC,m.reg_read(UC_ARM_REG_LR))
    h=u.hook_add(UC_HOOK_CODE,tx,begin=address(new,'uart3_tx_byte'),end=address(new,'uart3_tx_byte'))
    try:call(u,new,'modbus_process_frame')
    finally:u.hook_del(h)
    return sent
