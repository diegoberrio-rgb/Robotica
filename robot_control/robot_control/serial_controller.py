import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
import serial

class SerialController(Node):
    def __init__(self):
        super().__init__('serial_controller')

        self.ser = serial.Serial('/dev/ttyUSB0', 115200, timeout=1)

        self.subscription = self.create_subscription(
            Twist,
            '/cmd_vel',
            self.cmd_callback,
            10
        )

    def cmd_callback(self, msg):
        linear = msg.linear.x
        angular = msg.angular.z

        command = f"{linear},{angular}\n"
        self.ser.write(command.encode())

def main(args=None):
    rclpy.init(args=args)
    node = SerialController()
    rclpy.spin(node)
    node.destroy_node()
    rclpy.shutdown()