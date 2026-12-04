from glob import glob

from setuptools import find_packages, setup

package_name = 'mini_sentry'

setup(
    name=package_name,
    version='0.1.0',
    packages=find_packages(),
    data_files=[
        ('share/ament_index/resource_index/packages', ['resource/' + package_name]),
        ('share/' + package_name, ['package.xml']),
        ('share/' + package_name + '/config', glob('config/*.yaml') + glob('config/*.rviz')),
        ('share/' + package_name + '/launch', glob('launch/*.launch.py')),
        ('share/' + package_name + '/urdf', glob('urdf/*.urdf')),
    ],
    install_requires=['setuptools'],
    zip_safe=True,
    maintainer='nani',
    maintainer_email='nani@todo.todo',
    description='迷你值守车：启动、参数、RViz 配置、录包与回放',
    license='Apache-2.0',
)
