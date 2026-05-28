import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
from std_msgs.msg import Bool
import serial
import json
import threading

class SerialBridge(Node):
    def __init__(self):
        super().__init__('serial_bridge')

        self.tof_left_pub  = self.create_publisher(Bool, '/tof_left',     10)
        self.tof_right_pub = self.create_publisher(Bool, '/tof_right',    10)
        self.line_pub      = self.create_publisher(Bool, '/line_detected', 10)

        self.create_subscription(Twist, '/cmd_vel', self.cmd_callback, 10)

        try:
            self.ser = serial.Serial('/dev/ttyUSB0', 115200, timeout=1)
            self.get_logger().info('✅ Conectado a /dev/ttyUSB0')
        except Exception as e:
            self.get_logger().error(f'❌ Error serial: {e}')
            return

        self.thread = threading.Thread(target=self.read_serial, daemon=True)
        self.thread.start()

    def cmd_callback(self, msg):
        cmd = {
            "lx": round(msg.linear.x,  2),
            "az": round(msg.angular.z, 2)
        }
        line = json.dumps(cmd) + '\n'
        self.ser.write(line.encode())
        self.get_logger().info(f'→ ESP32: {line.strip()}')

    def read_serial(self):
        TOF_THRESHOLD = 300

        while True:
            try:
                raw = self.ser.readline().decode().strip()
                if not raw or not raw.startswith('{'):
                    continue

                data = json.loads(raw)

                tof_l = Bool()
                tof_r = Bool()
                tof_l.data = data.get('tof_izq', 9999) < TOF_THRESHOLD
                tof_r.data = data.get('tof_der', 9999) < TOF_THRESHOLD
                self.tof_left_pub.publish(tof_l)
                self.tof_right_pub.publish(tof_r)

                line_msg = Bool()
                line_msg.data = (
                    data.get('linea_izq', False) or
                    data.get('linea_der', False)
                )
                self.line_pub.publish(line_msg)

                self.get_logger().info(
                    f"← ESP32 | "
                    f"ToF L:{data.get('tof_izq')}mm "
                    f"R:{data.get('tof_der')}mm | "
                    f"Linea:{line_msg.data}"
                )

            except Exception as e:
                self.get_logger().warn(f'Serial error: {e}')

def main():
    rclpy.init()
    node = SerialBridge()
    rclpy.spin(node)
    node.destroy_node()
    rclpy.shutdown()
