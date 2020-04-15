/*
 * KubernetesObjectHelpersTests.cpp
 *
 * Copyright (C) 2018 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <boost/date_time.hpp>

#include "../KubernetesObjectHelpers.hpp"

#include <tests/TestThat.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

namespace {

class ValidationVisitor : public boost::static_visitor<bool>
{
public:
   ValidationVisitor(const std::string& hostPath) : hostPath_(hostPath) {}
   ValidationVisitor(const std::string& host, const std::string& nfsPath) : host_(host), nfsPath_(nfsPath) {}

   bool operator()(const HostMount& mount) const
   {
      return mount.path == hostPath_;
   }

   bool operator()(const NfsMount& mount) const
   {
      return mount.host == host_ && mount.path == nfsPath_;
   }

   bool operator()(const CephFsMount& mount) const
   {
      return false;
   }

   bool operator()(const GlusterFsMount& mount) const
   {
      return false;
   }

   bool operator()(const AzureFileMount& mount) const
   {
      return false;
   }

   bool operator()(const KubernetesPersistentVolumeClaimMount& mount) const
   {
      return false;
   }

   bool operator()(const PassthroughMount& mount) const
   {
      return false;
   }

private:
   std::string hostPath_;
   std::string host_;
   std::string nfsPath_;
};

} // anonymous namespace

test_context("KubernetesObjectHelpersTests")
{
   test_that("Can convert Kubernetes job to Launcher Job")
   {
      const std::string kubernetesJobStr =
            "{"
            "    \"metadata\": {"
            "       \"name\": \"495450375a2b394f386e7669564a582b315a676831773d3d\","
            "       \"namespace\": \"rstudio\","
            "       \"selfLink\": \"/apis/batch/v1/namespaces/rstudio/jobs/495450375a2b394f386e7669564a582b315a676831773d3d\","
            "       \"uid\": \"5110c583-342f-11e8-a41a-08002741d899\","
            "       \"resourceVersion\": \"124855\","
            "       \"creationTimestamp\": \"2018-03-30T15:30:46Z\","
            "       \"labels\": {"
            "           \"controller-uid\": \"5110c583-342f-11e8-a41a-08002741d899\","
            "           \"job-name\": \"495450375a2b394f386e7669564a582b315a676831773d3d\","
            "           \"name\": \"54657374204a6f62\","
            "           \"user\": \"6b6665696e61756572\","
            "           \"USER_TAG_0\": \"54657374206c6162656c2031\""
            "        }"
            "    },"
            "    \"spec\": {"
            "       \"parallelism\": 1,"
            "       \"completions\": 1,"
            "       \"backoffLimit\": 1,"
            "       \"selector\": {"
            "           \"matchLabels\": {"
            "               \"controller-uid\": \"5110c583-342f-11e8-a41a-08002741d899\""
            "            }"
            "        },"
            "       \"template\": {"
            "           \"metadata\": {"
            "               \"name\": \"495450375a2b394f386e7669564a582b315a676831773d3d\","
            "               \"creationTimestamp\": null,"
            "               \"labels\": {"
            "                   \"controller-uid\": \"5110c583-342f-11e8-a41a-08002741d899\","
            "                   \"job-name\": \"495450375a2b394f386e7669564a582b315a676831773d3d\""
            "                },"
            "               \"annotations\": {"
            "                     \"USER_TAG_0\": \"Echo Server\","
            "                     \"USER_TAG_1\": \"Engineering\","
            "                     \"name\": \"Test Job\","
            "                     \"stdin\": \"\","
            "                     \"user\": \"kfeinauer\""
            "                }"
            "            },"
            "           \"spec\": {"
            "              \"volumes\": ["
            "                   {"
            "                      \"name\": \"mount0\","
            "                      \"hostPath\": {"
            "                          \"path\": \"/hosthome/testuser/mount\","
            "                          \"type\": \"Directory\""
            "                      }"
            "                   },"
            "                   {"
            "                      \"name\": \"mount1\","
            "                      \"hostPath\": {"
            "                          \"path\": \"/hosthome/testuser/mount2\","
            "                          \"type\": \"Directory\""
            "                      }"
            "                   }"
            "               ],"
            "               \"containers\": ["
            "                    {"
            "                       \"name\": \"495450375a2b394f386e7669564a582b315a676831773d3d-container\","
            "                       \"image\": \"python:2.7\","
            "                       \"command\": ["
            "                           \"python\""
            "                        ],"
            "                       \"args\": ["
            "                           \"-c\","
            "                           \"import time\\nwhile True:\\n   i=5+5\\n   time.sleep(1)\""
            "                        ],"
            "                       \"workingDir\": \"/root\","
            "                       \"ports\": ["
            "                            {"
            "                                \"hostPort\": 2323,"
            "                                \"containerPort\": 5555,"
            "                                \"protocol\": \"TCP\""
            "                            }"
            "                        ],"
            "                       \"volumeMounts\": ["
            "                            {"
            "                                \"name\": \"mount0\","
            "                                \"mountPath\": \"/mount\""
            "                            },"
            "                            {"
            "                                \"name\": \"mount1\","
            "                                \"mountPath\": \"/mount2\","
            "                                \"readOnly\": true"
            "                            }"
            "                       ],"
            "                      \"resources\": {"
            "                            \"limits\": {"
            "                                \"cpu\": \"1\","
            "                                \"memory\": \"10Mi\""
            "                            }"
            "                       },"
            "                       \"terminationMessagePath\": \"/dev/termination-log\","
            "                       \"terminationMessagePolicy\": \"File\","
            "                       \"imagePullPolicy\": \"IfNotPresent\","
            "                       \"stdinOnce\": true"
            "                    }"
            "                ],"
            "               \"restartPolicy\": \"Never\","
            "               \"terminationGracePeriodSeconds\": 30,"
            "               \"dnsPolicy\": \"ClusterFirst\","
            "               \"securityContext\": {},"
            "               \"schedulerName\": \"default-scheduler\""
            "            }"
            "        }"
            "    },"
            "    \"status\": {"
            "       \"startTime\": \"2018-03-30T15:30:46Z\","
            "       \"active\": 1"
            "    }"
            "}";

      json::Value kubeJob;
      REQUIRE(kubeJob.parse(kubernetesJobStr));
      REQUIRE(kubeJob.isObject());

      JobPtr pJob;
      Error error = kubernetesJobObjectToJob(kubeJob.getObject(), &pJob);
      REQUIRE_FALSE(error);

      CHECK(pJob->name == "Test Job");
      CHECK(pJob->user == "kfeinauer");
      CHECK(pJob->workingDirectory == "/root");
      CHECK(pJob->tags.size() == 2);
      CHECK(pJob->tags.at(0) == "Echo Server");
      CHECK(pJob->tags.at(1) == "Engineering");
      CHECK(pJob->exposedPorts.size() == 1);
      CHECK(pJob->exposedPorts.at(0).targetPort == 2323);
      CHECK(pJob->exposedPorts.at(0).publishedPort == 5555);
      CHECK(pJob->exposedPorts.at(0).protocol == "TCP");
      CHECK(pJob->mounts.size() == 2);
      CHECK(pJob->mounts.at(0).mountPath == "/mount");
      CHECK(pJob->mounts.at(0).readOnly == false);
      CHECK(boost::apply_visitor(ValidationVisitor("/hosthome/testuser/mount"),
                                 pJob->mounts.at(0).mount));
      CHECK(pJob->mounts.at(1).mountPath == "/mount2");
      CHECK(pJob->mounts.at(1).readOnly == true);
      CHECK(boost::apply_visitor(ValidationVisitor("/hosthome/testuser/mount2"),
                                 pJob->mounts.at(1).mount));
      CHECK(pJob->resourceLimits.size() == 2);
      CHECK(pJob->resourceLimits.at(0).type == ResourceLimit::Type::CpuCount);
      CHECK(pJob->resourceLimits.at(0).value == "1");
      CHECK(pJob->resourceLimits.at(1).type == ResourceLimit::Type::Memory);
      CHECK(pJob->resourceLimits.at(1).value == "10Mi");
      CHECK(pJob->exe == "python");
      CHECK(pJob->args.size() == 2);
      CHECK(pJob->args.at(0) == "-c");
      CHECK(pJob->args.at(1) == "import time\nwhile True:\n   i=5+5\n   time.sleep(1)");
      CHECK(pJob->container.get().image == "python:2.7");
      CHECK(pJob->submissionTime == boost::posix_time::ptime(boost::gregorian::date(2018, 3, 30),
                                                             boost::posix_time::time_duration(15, 30, 46)));
      CHECK(pJob->lastUpdateTime == boost::posix_time::ptime(boost::gregorian::date(2018, 3, 30),
                                                             boost::posix_time::time_duration(15, 30, 46)));
   }

   test_that("Can parse kubernetes metric windows")
   {
      int window = getKubernetesWindow("30m15s");
      CHECK(window == 1815);

      // check invalid window - seconds must always be specified
      window = getKubernetesWindow("5m");
      CHECK(window == 30);

      window = getKubernetesWindow("1m0s");
      CHECK(window == 60);

      window = getKubernetesWindow("0m30s");
      CHECK(window == 30);

      window = getKubernetesWindow("15s");
      CHECK(window == 15);
   }

   test_that("Can parse kubernetes multiplier values")
   {
      double multiplier = getKubernetesMultiplier("");
      CHECK(multiplier == 0.0);

      multiplier = getKubernetesMultiplier("K");
      CHECK(multiplier == 1.E3);

      multiplier = getKubernetesMultiplier("M");
      CHECK(multiplier == 1.E6);

      multiplier = getKubernetesMultiplier("G");
      CHECK(multiplier == 1.E9);

      multiplier = getKubernetesMultiplier("T");
      CHECK(multiplier == 1.E12);

      multiplier = getKubernetesMultiplier("P");
      CHECK(multiplier == 1.E15);

      multiplier = getKubernetesMultiplier("E");
      CHECK(multiplier == 1.E18);

      multiplier = getKubernetesMultiplier("Ki");
      CHECK(multiplier == 1024.0);

      multiplier = getKubernetesMultiplier("Mi");
      CHECK(multiplier == getKubernetesMultiplier("Ki") * 1024.0);

      multiplier = getKubernetesMultiplier("Gi");
      CHECK(multiplier == getKubernetesMultiplier("Mi") * 1024.0);

      multiplier = getKubernetesMultiplier("Ti");
      CHECK(multiplier == getKubernetesMultiplier("Gi") * 1024.0);

      multiplier = getKubernetesMultiplier("Pi");
      CHECK(multiplier == getKubernetesMultiplier("Ti") * 1024.0);

      multiplier = getKubernetesMultiplier("Ei");
      CHECK(multiplier == getKubernetesMultiplier("Pi") * 1024.0);
   }
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

