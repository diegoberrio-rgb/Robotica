from setuptools import setup

package_name = 'robot_control'

setup(
    name=package_name,
    version='0.0.0',
    packages=[package_name],
    data_files=[
        ('share/ament_index/resource_index/packages',
            ['resource/' + package_name]),
        ('share/' + package_name, ['package.xml']),
    ],
    install_requires=['setuptools'],
    zip_safe=True,
    maintainer='diego',
    maintainer_email='diego@todo.todo',
    description='Robot control node',
    license='TODO',
    tests_require=['pytest'],
    entry_points={
        'console_scripts': [
            'rats_teleop = robot_control.rats_teleop:main',
            'serial_controller = robot_control.serial_controller:main',
            'auto_sumo = robot_control.auto_sumo:main',
            'serial_bridge     = robot_control.serial_bridge:main',
            'wifi_bridge = robot_control.wifi_bridge:main',
            'odom_bridge = robot_control.odom_bridge:main',
        ],
    },
)