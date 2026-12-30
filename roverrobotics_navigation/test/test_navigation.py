import ast
import math
import pathlib
import re

import pytest
import yaml

PKG = pathlib.Path(__file__).resolve().parents[1]
CONFIG = PKG / 'config'
LAUNCH = PKG / 'launch'
ROBOT_CONFIGS = sorted((PKG.parent / 'roverrobotics_bringup' / 'config' / 'robots').glob('*_config.yaml'))


def driver_params(path):
    return yaml.safe_load(path.read_text())['roverrobotics_driver']['ros__parameters']


def robot_id(path):
    return path.name.replace('_config.yaml', '')


@pytest.mark.parametrize('path', sorted(CONFIG.rglob('*.yaml')), ids=lambda p: str(p.relative_to(CONFIG)))
def test_every_yaml_parses(path):
    assert yaml.safe_load(path.read_text()) is not None


@pytest.mark.parametrize('path', sorted(LAUNCH.rglob('*.py')), ids=lambda p: p.name)
def test_launch_file_is_valid_and_names_real_configs(path):
    text = path.read_text()
    ast.parse(text, filename=str(path))
    known = {p.name for p in CONFIG.rglob('*.yaml')}
    # nav2_backend.launch.py defaults to nav2_bringup's own file of the same name
    assert set(re.findall(r"'([a-z0-9_]+\.yaml)'", text)) <= known


NAV2_PARAMS = [p for p in sorted(CONFIG.rglob('*.yaml'))
               if 'controller_server' in (yaml.safe_load(p.read_text()) or {})]


def test_nav2_params_found():
    assert {p.name for p in NAV2_PARAMS} >= {'nav2_params.yaml', 'route_server_params.yaml'}


@pytest.mark.parametrize('path', NAV2_PARAMS, ids=lambda p: p.name)
def test_nav2_publishes_plain_twist(path):
    """the driver subscribes to Twist; Nav2 publishes TwistStamped unless told otherwise"""
    params = yaml.safe_load(path.read_text())
    for server in ('controller_server', 'behavior_server', 'velocity_smoother'):
        assert params[server]['ros__parameters'].get('enable_stamped_cmd_vel') is False, server


@pytest.mark.parametrize('path', NAV2_PARAMS, ids=lambda p: p.name)
def test_nav2_params_use_lyrical_names(path):
    params = yaml.safe_load(path.read_text())
    bt = params['bt_navigator']['ros__parameters']
    assert 'error_code_names' not in bt, 'bt_navigator refuses to start with it'
    assert bt['error_code_name_prefixes']
    controller = params['controller_server']['ros__parameters']
    for name in controller['path_handler_plugins']:
        assert controller[name]['plugin']
    follow_path = controller['FollowPath']
    assert follow_path[follow_path['motion_model']]['plugin'].startswith('mppi::')


FOOTPRINTS = yaml.safe_load((CONFIG / 'robot_footprints.yaml').read_text())


def robot_rewrites(footprint, nav2_params):
    """robot_rewrites() of navigation.launch.py, without importing the file: it needs nav2_common, which is optional"""
    tree = ast.parse((LAUNCH / 'navigation.launch.py').read_text())
    tree.body = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name in ('corner_radius', 'robot_rewrites')]
    scope = {'math': math, 'yaml': yaml}
    exec(compile(tree, 'navigation.launch.py', 'exec'), scope)
    return scope['robot_rewrites'](footprint, nav2_params)


def test_every_robot_has_a_footprint():
    assert set(FOOTPRINTS) >= {'mini', 'miti', 'max', 'mega', 'pro', 'zero'}


@pytest.mark.parametrize('robot', FOOTPRINTS)
def test_footprint_is_an_outline_around_base_link(robot):
    corners = yaml.safe_load(FOOTPRINTS[robot])
    assert len(corners) >= 3
    for (x1, y1), (x2, y2) in zip(corners, corners[1:] + corners[:1]):
        assert x1 * y2 - x2 * y1 < 0.0, 'corners go clockwise around base_link'
        assert 0.1 < math.hypot(x1, y1) < 1.5, 'corners are in metres'


@pytest.mark.parametrize('path', ROBOT_CONFIGS, ids=robot_id)
def test_footprint_covers_the_wheels(path):
    p = driver_params(path)
    if not {'robot_length', 'wheel_radius'} <= p.keys():
        pytest.skip('no wheel geometry in the config')
    corners = yaml.safe_load(FOOTPRINTS[p['robot_type']])
    assert max(x for x, _ in corners) >= p['robot_length'] / 2 + p['wheel_radius']


@pytest.mark.parametrize('path', NAV2_PARAMS, ids=lambda p: p.name)
@pytest.mark.parametrize('robot', FOOTPRINTS)
def test_robot_rewrites(robot, path):
    params = yaml.safe_load(path.read_text())
    rewrites = robot_rewrites(FOOTPRINTS[robot], params)
    for costmap in ('local_costmap', 'global_costmap'):
        prefix = f'{costmap}.{costmap}.ros__parameters'
        before = params[costmap][costmap]['ros__parameters']
        corners = yaml.safe_load(FOOTPRINTS[robot])
        half_width = min(abs(y) for _, y in corners)
        inflation = float(rewrites[f'{prefix}.inflation_layer.inflation_radius'])
        assert rewrites[f'{prefix}.footprint'] == FOOTPRINTS[robot]
        assert inflation >= before['inflation_layer']['inflation_radius']
        assert inflation > half_width + before['footprint_padding'], 'Nav2 needs more than the inscribed radius'


def test_ekf_is_started_as_a_lifecycle_node():
    """ekf_node stays unconfigured, and publishes nothing, unless something activates it"""
    tree = ast.parse((LAUNCH / 'common' / 'robot_localizer.launch.py').read_text())
    ekf = [c for c in ast.walk(tree) if isinstance(c, ast.Call)
           and any(k.arg == 'executable' and getattr(k.value, 'value', None) == 'ekf_node' for k in c.keywords)]
    assert len(ekf) == 1
    assert ekf[0].func.id == 'LifecycleNode'
    assert {k.arg: getattr(k.value, 'value', None) for k in ekf[0].keywords}['autostart'] is True
