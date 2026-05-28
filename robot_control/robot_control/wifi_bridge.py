import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
import socket
import json

class WifiBridge(Node):
    def __init__(self):
        super().__init__('wifi_bridge')
        self.esp32_ip   = '192.168.1.9'  # cambia por tu IP
        self.esp32_port = 4210
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.get_logger().info(f'WiFi bridge listo → {self.esp32_ip}:{self.esp32_port}')
        self.create_subscription(Twist, '/cmd_vel', self.cmd_callback, 10)

    def cmd_callback(self, msg):
        cmd = {
            "lx": round(msg.linear.x,  2),
            "az": round(msg.angular.z, 2)
        }
        data = json.dumps(cmd).encode()
        for _ in range(3):
            self.sock.sendto(data, (self.esp32_ip, self.esp32_port))
        self.get_logger().info(f'→ ESP32: {cmd}')

def main():
    rclpy.init()
    node = WifiBridge()
    rclpy.spin(node)
    node.destroy_node()
    rclpy.shutdown()