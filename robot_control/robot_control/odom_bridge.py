import rclpy
from rclpy.node import Node
from nav_msgs.msg import Odometry

class OdomBridge(Node):
    def __init__(self):
        super().__init__('odom_bridge')
        self.sub = self.create_subscription(
            Odometry, '/odom_real', self.callback, 10)
        self.pub = self.create_publisher(
            Odometry, '/odom', 10)
        self.get_logger().info('Odom bridge iniciado')

    def callback(self, msg):
        msg.header.frame_id = 'odom'
        msg.child_frame_id = 'base_footprint'
        self.pub.publish(msg)

def main():
    rclpy.init()
    node = OdomBridge()
    rclpy.spin(node)
    node.destroy_node()
    rclpy.shutdown()
