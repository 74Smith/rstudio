from typing import Callable, Dict
from kubernetes import client, config
import base64
import os
import docker
from docker import APIClient
import requests
import json

def create_cluster(cluster_name: str, os_arch: str):
    # Create k3d cluster
    dev_container_network_name = f"workbench-{os_arch}_default"
    home_dir_named_volume = f"home_dirs-{os_arch}"

    try:
        os.system(
            f"k3d cluster create {cluster_name} --network {dev_container_network_name} --volume {home_dir_named_volume}:/home --api-port 6443 --registry-create {cluster_name}-registry"
        )
    except:
        print(f"Failed to create cluster {cluster_name}.")
        exit(1)


def create_if_not_exists(
    read: Callable,
    create: Callable,
) -> None:
    try:
        read()
    except client.rest.ApiException as e:
        if e.status == 404:
            create()
        else:
            print(f"Something went wrong: {e}")


def create_namespace(v1: client.CoreV1Api):
    create_if_not_exists(
        read=lambda: v1.read_namespace("pwb"),
        create=lambda: v1.create_namespace(
            client.V1Namespace(metadata=client.V1ObjectMeta(name="pwb"))
        ),
    )
    if v1.read_namespace("pwb") is not None:
        print("Namespace pwb created successfully.")
    else:
        print("Failed to create namespace pwb.")
        exit(1)


def create_service_account(v1: client.CoreV1Api):
    create_if_not_exists(
        read=lambda: v1.read_namespaced_service_account("job-launcher", "pwb"),
        create=lambda: v1.create_namespaced_service_account(
            "pwb",
            client.V1ServiceAccount(metadata=client.V1ObjectMeta(name="job-launcher")),
        ),
    )
    if v1.read_namespaced_service_account("job-launcher", "pwb") is not None:
        print("Service account job-launcher created successfully.")
    else:
        print("Failed to create service account job-launcher.")
        exit(1)


def create_service_account_secret(v1: client.CoreV1Api):
    create_if_not_exists(
        read=lambda: v1.read_namespaced_secret("job-launcher-token", "pwb"),
        create=lambda: v1.create_namespaced_secret(
            "pwb",
            client.V1Secret(
                metadata=client.V1ObjectMeta(
                    name="job-launcher-token",
                    annotations={"kubernetes.io/service-account.name": "job-launcher"},
                ),
                type="kubernetes.io/service-account-token",
            ),
        ),
    )
    if (
        v1.read_namespaced_secret(name="job-launcher-token", namespace="pwb")
        is not None
    ):
        print("Service account secret job-launcher-token created successfully.")
    else:
        print("Failed to create service account secret job-launcher-token.")
        exit(1)


def create_job_launcher_role(policy_api: client.RbacAuthorizationV1Api):
    create_if_not_exists(
        read=lambda: policy_api.read_namespaced_role("job-launcher-role", "pwb"),
        create=lambda: policy_api.create_namespaced_role(
            namespace="pwb",
            body=client.V1Role(
                metadata=client.V1ObjectMeta(name="job-launcher-role"),
                rules=[
                    client.V1PolicyRule(
                        api_groups=[""],
                        resources=["pods", "pods/log", "pods/attach", "pods/exec"],
                        verbs=[
                            "get",
                            "create",
                            "update",
                            "patch",
                            "watch",
                            "list",
                            "delete",
                        ],
                    ),
                    client.V1PolicyRule(
                        api_groups=[""],
                        resources=["events"],
                        verbs=["watch"],
                    ),
                    client.V1PolicyRule(
                        api_groups=["batch"],
                        resources=["jobs"],
                        verbs=[
                            "create",
                            "update",
                            "patch",
                            "get",
                            "watch",
                            "list",
                            "delete",
                        ],
                    ),
                    client.V1PolicyRule(
                        api_groups=[""],
                        resources=["services"],
                        verbs=["create", "get", "watch", "list", "delete"],
                    ),
                    client.V1PolicyRule(
                        api_groups=["metrics.k8s.io"],
                        resources=["pods"],
                        verbs=["get"],
                    ),
                    client.V1PolicyRule(
                        api_groups=[""],
                        resources=["serviceaccounts"],
                        verbs=["list"],
                    ),
                ],
            ),
        ),
    )
    if (
        policy_api.read_namespaced_role(name="job-launcher-role", namespace="pwb")
        is not None
    ):
        print("Role job-launcher-role created successfully.")
    else:
        print("Failed to create role job-launcher-role.")
        exit(1)


def create_job_launcher_rolebinding(policy_api: client.RbacAuthorizationV1Api):
    create_if_not_exists(
        read=lambda: policy_api.read_namespaced_role_binding(
            name="job-launcher-rolebinding", namespace="pwb"
        ),
        create=lambda: policy_api.create_namespaced_role_binding(
            namespace="pwb",
            body=client.V1RoleBinding(
                metadata=client.V1ObjectMeta(name="job-launcher-rolebinding"),
                role_ref=client.V1RoleRef(
                    api_group="", kind="Role", name="job-launcher-role"
                ),
                subjects=[
                    client.RbacV1Subject(
                        kind="ServiceAccount", name="job-launcher", namespace="pwb"
                    )
                ],
            ),
        ),
    )
    if (
        policy_api.read_namespaced_role_binding(
            name="job-launcher-rolebinding", namespace="pwb"
        )
        is not None
    ):
        print("RoleBinding job-launcher-rolebinding created successfully.")
    else:
        print("Failed to create rolebinding job-launcher-rolebinding.")
        exit(1)


def create_job_launcher_clusterrole(policy_api: client.RbacAuthorizationV1Api):
    create_if_not_exists(
        read=lambda: policy_api.read_cluster_role("job-launcher-clusterrole"),
        create=lambda: policy_api.create_cluster_role(
            body=client.V1ClusterRole(
                metadata=client.V1ObjectMeta(name="job-launcher-clusterrole"),
                rules=[
                    client.V1PolicyRule(
                        api_groups=[""],
                        resources=["nodes"],
                        verbs=[
                            "get",
                            "watch",
                            "list",
                        ],
                    ),
                ],
            )
        ),
    )
    if policy_api.read_cluster_role("job-launcher-clusterrole") is not None:
        print("ClusterRole job-launcher-clusterrole created successfully.")
    else:
        print("Failed to create clusterrole job-launcher-clusterrole.")
        exit(1)


def create_job_launcher_clusterrolebinding(policy_api: client.RbacAuthorizationV1Api):
    create_if_not_exists(
        read=lambda: policy_api.read_cluster_role_binding(
            "job-launcher-clusterrolebinding"
        ),
        create=lambda: policy_api.create_cluster_role_binding(
            body=client.V1ClusterRoleBinding(
                metadata=client.V1ObjectMeta(name="job-launcher-clusterrolebinding"),
                role_ref=client.V1RoleRef(
                    api_group="rbac.authorization.k8s.io",
                    kind="ClusterRole",
                    name="job-launcher-clusterrole",
                ),
                subjects=[
                    client.RbacV1Subject(
                        kind="ServiceAccount", name="job-launcher", namespace="pwb"
                    )
                ],
            ),
        ),
    )
    if (
        policy_api.read_cluster_role_binding("job-launcher-clusterrolebinding")
        is not None
    ):
        print(
            "ClusterRoleBinding job-launcher-clusterrolebinding created successfully."
        )
    else:
        print("Failed to create clusterrolebinding job-launcher-clusterrolebinding.")
        exit(1)


def build_and_push_session_image(cluster_name: str, branch_name: str) -> str:
    # if "/var/run/docker.sock" doesn't exist, check the home directory
    if not os.path.exists("/var/run/docker.sock"):
        if os.path.exists(f"{os.environ['HOME']}/.docker/run/docker.sock"):
            os.environ["DOCKER_HOST"] = f"unix://{os.environ['HOME']}/.docker/run/docker.sock"

    docker_client = docker.from_env()
    registry_container = docker_client.containers.get(f"{cluster_name}-registry")
    registry_port = registry_container.ports["5000/tcp"][0]["HostPort"]
    
    pwb_json_url = "https://dailies.rstudio.com/rstudio/{}/index.json".format(
        branch_name.strip()
    )
    print(f"Getting latest builds from {pwb_json_url}")
    response = requests.get(pwb_json_url)
    if response.status_code != 200:
        print("Failed to get latest builds: {}".format(response.text))
        exit(1)
    pwb_json = response.json()
    local_arch = os.uname().machine
    latest_version = pwb_json["workbench"]["platforms"][f"noble-{local_arch}"][
        "version"
    ].replace("+", "-")
    tag = f"localhost:{registry_port}/pwb-session:{latest_version}"
    print(f"Building session image with tag {tag}")
    api = APIClient(base_url=os.environ.get("DOCKER_HOST", "unix://var/run/docker.sock"))
    for line in api.build(
        path=".devcontainer/containers/session-image",
        dockerfile="Dockerfile.noble",
        tag=tag,
        buildargs={"WORKBENCH_VERSION": latest_version},
    ):
        line = line.decode("utf-8").strip()
        for line in line.split("\n"):
            try:
                print(json.loads(line)["stream"].strip())
            except:
                pass

    print(f"Pushing session image to {tag}")
    for line in docker_client.images.push(tag, stream=True, decode=True):
        print(line)
    return f"{cluster_name}-registry:5000/pwb-session:{latest_version}"


def setup_k8s(env: Dict[str, str], os_arch: str, branch_name: str) -> None:
    # Check if k3d is installed
    try:
        # command -v
        os.system("command -v k3d")
    except:
        print("k3d is not installed. Please install k3d before running this script.")
        exit(1)

    if os_arch is None:
        print("OS_ARCH is not set. Please set the OS_ARCH environment variable.")
        exit(1)

    # Check if k3d cluster is running
    cluster_name = f"workbench-cluster-{os_arch.replace('_', '-')}"
    is_cluster_running = os.system(f"k3d cluster get {cluster_name}")
    if is_cluster_running != 0:
        # Create k3d cluster
        create_cluster(cluster_name, os_arch)

    config.load_kube_config(context=f"k3d-{cluster_name}")
    v1 = client.CoreV1Api()

    create_namespace(v1)

    create_service_account(v1)

    create_service_account_secret(v1)

    policy_api = client.RbacAuthorizationV1Api()

    create_job_launcher_role(policy_api)

    create_job_launcher_rolebinding(policy_api)

    create_job_launcher_clusterrole(policy_api)

    create_job_launcher_clusterrolebinding(policy_api)

    env["KUBERNETES_NAMESPACE"] = "pwb"
    env["KUBERNETES_API_URL"] = f"https://k3d-{cluster_name}-serverlb:6443"
    secret = v1.read_namespaced_secret(name="job-launcher-token", namespace="pwb")
    if isinstance(secret, client.V1Secret):
        env["KUBERNETES_TOKEN"] = base64.b64decode(secret.data["token"]).decode("utf-8")
    else:
        print("Failed to get service account token.")
        exit(1)

    # internal_tag = build_and_push_session_image(cluster_name, branch_name)
    # env["PWB_SESSION_IMAGE"] = internal_tag


# For testing purposes
if __name__ == "__main__":
    env = {}
    setup_k8s(env, "jammy-arm64", "kousa-dogwood")
    print(env)
