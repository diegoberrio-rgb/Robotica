import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist

class RatsTeleop(Node):
    def __init__(self):
        super().__init__('rats_teleop')
        self.sub = self.create_subscription(
            Twist, '/cmd_vel_raw', self.callback, 10)
        self.pub = self.create_publisher(Twist, '/cmd_vel', 10)
        self.timer = self.create_timer(0.2, self.timeout_callback)
        self.last_msg_time = self.get_clock().now()
        self.get_logger().info('rats_teleop iniciado')

    def callback(self, msg):
        self.last_msg_time = self.get_clock().now()
        twist = Twist()
        lx = -msg.angular.z 
        az = msg.linear.x * 3.0
        twist.linear.x  = max(-1.0, min(1.0, lx))
        twist.angular.z = max(-1.0, min(1.0, az))
        self.pub.publish(twist)

    def timeout_callback(self):
        elapsed = (self.get_clock().now() - self.last_msg_time).nanoseconds / 1e9
        if elapsed > 0.2:
            self.pub.publish(Twist())

    def destroy_node(self):
        self.pub.publish(Twist())
        super().destroy_node()

def main():
    rclpy.init()
    node = RatsTeleop()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()